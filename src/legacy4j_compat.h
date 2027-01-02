#ifndef TESSEL_LEGACY4J_COMPAT_H
#define TESSEL_LEGACY4J_COMPAT_H

#include <stddef.h>

// Legacy4J save-cache compatibility for PS4/Orbis.
//
// Legacy4J 1.21.11-1.9.1 defaults `saveCache` to true, which redirects
// Minecraft to <game_dir>/current-world and copies worlds between
// current-world and saves/ with Apache Commons IO FileUtils.copyDirectory.
// That copy requires file timestamp updates (BasicFileAttributeView.setTimes /
// File.setLastModified), which fail on the Orbis runtime because libc's
// utimensat/futimesat are ENOSYS stubs, leaving the new world only in
// current-world and failing existing-world loads.
//
// Verified in the Legacy4J jar: LegacySaveCache.getLevelStorageSource()
// returns the normal Minecraft level source (saves/) whenever the
// `saveCache` option is false; CreationList creates/imports worlds through
// that source; SaveRenderableList/LoadSaveScreen skip the current-world copy
// when saveCache is false; and ClientMinecraftServerMixin only calls
// LegacySaveCache.saveLevel when isCurrentWorldSource() is true, which is
// false for saves/. So forcing `saveCache: false` makes Legacy4J save and load
// straight from saves/ without touching current-world.

enum Legacy4jSaveCacheResult {
    LEGACY4J_SAVECACHE_NOT_INSTALLED = 0,
    LEGACY4J_SAVECACHE_UNCHANGED = 1, // already false; file untouched
    LEGACY4J_SAVECACHE_UPDATED = 2,   // existing config patched to false
    LEGACY4J_SAVECACHE_CREATED = 3,   // first launch: minimal config written
    LEGACY4J_SAVECACHE_ERROR = -1
};

// True when <game_dir>/mods contains a Legacy4J .jar.
bool legacy4j_installed(const char *game_dir);

// Ensures <game_dir>/config/legacy/client_options.json has
// `"saveCache": false` before launch when Legacy4J is installed, preserving
// all other settings. Creates the config on first launch if it is missing.
// Never touches saves/, current-world/ or Legacy4J world data.
int legacy4j_disable_save_cache(const char *data_root, const char *game_dir,
                                char *err, size_t err_sz);

// Read-only scan for complete worlds left in <game_dir>/current-world/:
// a direct real subdirectory containing a regular level.dat file. Copies the
// first (lexicographically smallest) name and full path for a launcher warning
// and returns the total number found (0 when none or the folder is absent).
// Never moves, renames or deletes anything.
int legacy4j_find_complete_current_world(const char *game_dir, char *name,
                                         size_t name_sz, char *path,
                                         size_t path_sz);

#endif
