#pragma once

#include <stddef.h>
#include "controls.h"
#include "diagnostics.h"
#include "profiles.h"

// Launcher settings backup: a single allowlisted text file in /data/tessel/
// containing controls, diagnostics and launch profiles (including per-profile
// RAM/JVM options, colors and play statistics). It never contains account data,
// tokens, the offline profile, the client_id or arbitrary runtime files.
#define SETTINGS_BACKUP_PATH "/data/tessel/settings_backup.cfg"
#define SETTINGS_BACKUP_MAX_TEXT 65536
#define SETTINGS_BACKUP_MAX_LINE 512

struct TesselSettingsBackup {
    ControlSettings controls;
    DiagnosticsSettings diagnostics;
    ProfileStore profiles;
};

void settings_backup_defaults(TesselSettingsBackup *b);

// Pure serialization/parsing (host-testable, no filesystem access).
bool settings_backup_encode(const TesselSettingsBackup *b, char *out,
                            size_t out_sz, char *err, size_t err_sz);
bool settings_backup_decode(const char *text, TesselSettingsBackup *out,
                            char *err, size_t err_sz);

// Atomic backup file write (unique temp + 0644 + fsync + rename) and bounded
// regular-file read.
bool settings_backup_write(const char *path, const TesselSettingsBackup *b,
                           char *err, size_t err_sz);
bool settings_backup_read(const char *path, TesselSettingsBackup *out,
                          char *err, size_t err_sz);

// Applies an already validated backup to the three config paths using the
// existing atomic savers. If a later save fails, earlier files are restored
// from their previous contents (or removed if they did not exist).
bool settings_backup_apply(const TesselSettingsBackup *b,
                           const char *controls_path,
                           const char *diagnostics_path,
                           const char *profiles_path,
                           char *err, size_t err_sz);
