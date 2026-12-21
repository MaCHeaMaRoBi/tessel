#pragma once

#include <stddef.h>

// Resource pack manager helpers: list local user-supplied packs under
// <game_dir>/resourcepacks and enable/disable them by editing options.txt.
// Host-testable; no Orbis headers and no pack downloads/bundled packs.
#define MAX_RESOURCE_PACKS 64
#define RESOURCE_PACK_NAME_MAX 128

struct ResourcePackEntry {
    char name[RESOURCE_PACK_NAME_MAX];
    bool is_zip;
    bool enabled;
};

struct ResourcePackList {
    int count;
    ResourcePackEntry items[MAX_RESOURCE_PACKS];
};

// Direct-child name validation: non-empty, bounded, no path separators or
// control characters, and not dot-prefixed.
bool resource_packs_valid_name(const char *name);

// Builds <game_dir>/resourcepacks/<name> after validating name.
bool resource_packs_path(const char *game_dir, const char *name, char *out,
                         size_t out_sz);

// Lists valid direct children of <game_dir>/resourcepacks: folders containing a
// regular pack.mcmeta and regular lowercase *.zip files. Skips symlinks,
// non-regular entries and dot files. Enabled flags come from the effective
// (last) resourcePacks line in <game_dir>/options.txt. Returns the number of
// entries stored in out; a malformed/unreadable options.txt sets err but still
// returns the pack list with enabled=false.
int resource_packs_list(const char *game_dir, ResourcePackList *out, char *err,
                        size_t err_sz);

// Toggles one existing local pack by direct child name. Enabling appends the
// canonical "file/<name>" id at the end if absent; disabling removes
// "file/<name>" and legacy bare "<name>" (never reserved built-in ids).
// Preserves unknown lines, duplicate lines, line endings and final-newline
// state byte-for-byte; only the last resourcePacks line is read/rewritten.
// Missing options.txt is created only when enabling (with a "vanilla"
// baseline). Existing options.txt is backed up to options.txt.bak atomically
// before an actual change; no-op toggles do not rewrite or replace the backup.
bool resource_packs_set_enabled(const char *game_dir, const char *pack_name,
                                bool enable, char *err, size_t err_sz);
