#pragma once

#include <stddef.h>

// Launch profiles: each profile is a name tied to one Minecraft version.
// Persisted to /data/tessel/launch_profiles.cfg and used by Play / Play Offline.
#define MAX_LAUNCH_PROFILES 32
#define PROFILE_NAME_MAX 64
#define PROFILE_VERSION_MAX 64
#define PROFILE_LOADER_MAX 16
#define PROFILE_FABRIC_LOADER_MAX 32

struct LaunchProfile {
    char name[PROFILE_NAME_MAX];
    char version[PROFILE_VERSION_MAX];
    char loader[PROFILE_LOADER_MAX];               // "vanilla" or "fabric"
    char fabric_loader[PROFILE_FABRIC_LOADER_MAX]; // Fabric Loader version
};

struct ProfileStore {
    LaunchProfile items[MAX_LAUNCH_PROFILES];
    int count;
    int active; // index into items, or -1 when empty
};

void profiles_defaults(ProfileStore *s);
bool profiles_load(const char *path, ProfileStore *s);
bool profiles_save(const char *path, const ProfileStore *s);
bool profiles_add(ProfileStore *s, const char *name, const char *version);
// Adds a profile with loader = "vanilla" or "fabric" (+ Fabric Loader version).
bool profiles_add_ex(ProfileStore *s, const char *name, const char *version,
                     const char *loader, const char *fabric_loader);
// Adds or updates a profile by name (used when installing/refreshing Fabric).
bool profiles_upsert_ex(ProfileStore *s, const char *name, const char *version,
                        const char *loader, const char *fabric_loader, bool *added);
bool profiles_is_fabric(const LaunchProfile *p);
int profiles_find_name(const ProfileStore *s, const char *name);
int profiles_find_version(const ProfileStore *s, const char *version);
bool profiles_set_active(ProfileStore *s, int index);
bool profiles_set_active_name(ProfileStore *s, const char *name);
const LaunchProfile *profiles_active(const ProfileStore *s);

// Adds a profile (named after the version) for every version directory with a
// valid install completion marker (checked on the fast path; full SHA-1
// verification and legacy migration run on a worker). versions_dir is
// <data_root>/versions. Returns true if the store changed.
bool profiles_sync_installed(ProfileStore *s, const char *versions_dir);

// Game directory for a profile. The legacy default 26.4.1 profile keeps
// /data/tessel/game; other profiles get /data/tessel/games/<sanitized name>.
bool profiles_game_dir(const LaunchProfile *p, char *out, size_t out_sz);
bool profiles_valid_version(const char *version);
