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
#define WORLD_BACKUP_MANIFEST_VERSION 2
#define WORLD_BACKUP_MAX_FILES 65536
#define WORLD_BACKUP_SIDECAR_MAX (16u * 1024u * 1024u)
#define WORLD_BACKUP_REL_PATH_MAX 1024
#define WORLD_BACKUP_LINE_MAX 4096
#define WORLD_BACKUP_FILES_NAME "files.sha1"
#define WORLD_BACKUP_FILES_HEADER "tessel-world-files=1"

enum WorldBackupOrigin {
    WORLD_BACKUP_ORIGIN_MANUAL = 0,
    WORLD_BACKUP_ORIGIN_SAFETY_RESTORE,
    WORLD_BACKUP_ORIGIN_SAFETY_DELETE,
};

enum WorldStage {
    WORLD_STAGE_NONE = 0,
    WORLD_STAGE_MEASURE,
    WORLD_STAGE_COPY,
    WORLD_STAGE_VERIFY,
    WORLD_STAGE_SAFETY_BACKUP,
    WORLD_STAGE_SWAP,
    WORLD_STAGE_DELETE,
};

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
    int manifest_version;
    bool has_hashes;
    bool legacy;
    int origin;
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
    int stage;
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

// Cleans up hidden staging folders left by interrupted delete/restore/backup
// operations. If a restore was interrupted after moving the original world
// aside but before putting the replacement in place, the original world is
// renamed back. Never follows symlinks; returns the number of leftovers fixed.
int worlds_cleanup_leftovers(const char *game_dir, const char *backup_root);

void worlds_manifest_encode(const char *in, char *out, size_t out_sz);
bool worlds_manifest_decode(const char *in, char *out, size_t out_sz);
bool worlds_format_utc_timestamp(long long unix_seconds, char *out, size_t out_sz);
void worlds_format_utc_datetime(long long unix_seconds, char *out, size_t out_sz);

// Lists direct child world directories under <game_dir>/saves, parses level.dat
// metadata, measures sizes with seek-based helpers and sorts newest first.
// Returns number of entries stored in out (0 for missing/empty/bad args).
int worlds_list(const char *game_dir, WorldList *out);

// Lists valid timestamped backups for `world_folder` under `backup_root`.
// Version 1 backups are listed as legacy/unverified; version 2 backups require
// a structurally valid files.sha1 sidecar.
int worlds_list_backups(const char *backup_root, const char *world_folder,
                        WorldBackupList *out);

// Preflight check: need_bytes + reserve <= free. Unknown free space returns
// WORLD_SPACE_UNKNOWN so callers can warn but still use ENOSPC-safe staging.
WorldFreeSpaceResult worlds_backup_preflight(const char *backup_root,
                                             long long need_bytes,
                                             WorldFreeSpaceFn space_fn,
                                             long long *free_out);

// Creates a timestamped version-2 hashed backup under
// backup_root/<backup_id>/{world,manifest.txt,files.sha1}.
// disk_free_fn may be NULL (treated as unknown space). Progress/cancel callbacks
// may be NULL. On failure/cancel no final backup directory is left behind.
bool worlds_backup_create(const char *game_dir, const char *world_folder,
                          const char *profile_name, const char *backup_root,
                          long long now_unix, WorldFreeSpaceFn space_fn,
                          char *backup_id_out, size_t id_sz,
                          char *err, size_t err_sz,
                          WorldProgressFn progress, void *progress_ctx,
                          WorldCancelFn cancelled, void *cancel_ctx);

// Verifies a v1/v2 backup, stages the payload with streaming hash checks,
// creates an automatic hashed safety backup of an existing target world
// (origin=safety-restore), then swaps it into place. Existing data is restored
// on swap failure. v1 backups restore without hash verification and set
// *legacy_unverified_out; *safety_backup_id_out reports the safety backup when
// one was created (even if a later cancel/failure keeps it).
bool worlds_backup_restore(const char *game_dir, const char *world_folder,
                           const char *profile_name,
                           const char *backup_root, const char *backup_id,
                           long long now_unix, WorldFreeSpaceFn space_fn,
                           char *safety_backup_id_out, size_t safety_id_sz,
                           bool *legacy_unverified_out,
                           char *err, size_t err_sz,
                           WorldProgressFn progress, void *progress_ctx,
                           WorldCancelFn cancelled, void *cancel_ctx);

// Creates an automatic hashed safety backup (origin=safety-delete) before
// deleting <game_dir>/saves/<world_folder>; aborts delete if the safety backup
// fails/cancels. Recursively deletes without following symlinks and never
// touches existing backups or the safety backup.
bool worlds_delete(const char *game_dir, const char *world_folder,
                   const char *profile_name, const char *backup_root,
                   long long now_unix, WorldFreeSpaceFn space_fn,
                   char *safety_backup_id_out, size_t safety_id_sz,
                   char *err, size_t err_sz,
                   WorldProgressFn progress, void *progress_ctx,
                   WorldCancelFn cancelled, void *cancel_ctx);
