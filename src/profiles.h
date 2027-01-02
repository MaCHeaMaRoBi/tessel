#pragma once

#include <stddef.h>
#include <stdint.h>
#include "profile_jvm.h"

// Launch profiles: each profile is a name tied to one Minecraft version.
// Persisted to /data/tessel/launch_profiles.cfg and used by Home Play.
#define MAX_LAUNCH_PROFILES 32
#define PROFILE_NAME_MAX 64
#define PROFILE_VERSION_MAX 64
#define PROFILE_LOADER_MAX 16
#define PROFILE_FABRIC_LOADER_MAX 32
#define PROFILE_RAM_MIN 512
#define PROFILE_RAM_MAX 1536
#define PROFILE_RAM_DEFAULT 768
#define PROFILE_RESOLUTION_DEFAULT 1080
#define PROFILE_JVM_ARGS_MAX TESSEL_JVM_ARGS_MAX
#define MAX_PROFILE_TOMBSTONES 64
#define PROFILE_PLAY_COUNT_MAX 1000000000u
// Largest timestamp accepted from launch_profiles.cfg (9999-12-31 23:59:59 UTC).
#define PROFILE_LAST_PLAYED_MAX 253402300799ull
#define PROFILE_COLOR_COUNT 8

enum ProfileColorId {
    PROFILE_COLOR_BLUE = 0, // default accent
    PROFILE_COLOR_TEAL,
    PROFILE_COLOR_GREEN,
    PROFILE_COLOR_AMBER,
    PROFILE_COLOR_ORANGE,
    PROFILE_COLOR_PINK,
    PROFILE_COLOR_PURPLE,
    PROFILE_COLOR_GRAY
};

enum ProfileGraphicsBackend {
    PROFILE_GRAPHICS_VULKAN = 0, // default
    PROFILE_GRAPHICS_OPENGL = 1  // opt-in Experimental (OpenGL-viable versions)
};

// Per-profile render/simulation distance preset. Balanced is the default
// (and matches the existing patch: renderDistance 6, simulationDistance 5).
// Keep leaves the game's distance settings untouched.
enum ProfilePerformance {
    PROFILE_PERF_BALANCED = 0, // default
    PROFILE_PERF_LOW = 1,
    PROFILE_PERF_FAR = 2,      // can crash, especially on Vulkan versions
    PROFILE_PERF_KEEP = 3,     // leave the game's distance settings alone
};

struct LaunchProfile {
    char name[PROFILE_NAME_MAX];
    char version[PROFILE_VERSION_MAX];
    char loader[PROFILE_LOADER_MAX];               // "vanilla" or "fabric"
    char fabric_loader[PROFILE_FABRIC_LOADER_MAX]; // Fabric Loader version
    int ram_mb;                                    // 512..1536, default 768
    int resolution_h;                              // 720 or 1080, default 1080
    char jvm_args[PROFILE_JVM_ARGS_MAX];           // validated extra JVM options
    uint64_t last_played;                          // Unix UTC seconds, 0 = never
    unsigned int play_count;                       // saturating launch counter
    unsigned char color;                           // ProfileColorId, default blue
    unsigned char graphics_backend;                // ProfileGraphicsBackend, default Vulkan
    unsigned char performance;                     // ProfilePerformance, default Balanced
    unsigned char online_skins;                    // 0 off (default), 1 on
    unsigned char native_controller;               // 0 off (default), 1 on (Experimental)
};

struct ProfileStore {
    LaunchProfile items[MAX_LAUNCH_PROFILES];
    int count;
    int active; // index into items, or -1 when empty
    // Auto-sync tombstones: installed versions whose generated profile was
    // explicitly deleted and should not silently reappear.
    char tombstones[MAX_PROFILE_TOMBSTONES][PROFILE_VERSION_MAX];
    int tombstone_count;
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
bool profiles_valid_ram(int ram_mb);
bool profiles_valid_jvm_args(const char *args);
bool profiles_valid_name(const char *name);
bool profiles_valid_loader_pair(const char *loader, const char *fabric_loader);
void profiles_record_launch(ProfileStore *s, int index, uint64_t wall_seconds);
// Formats last_played as "Never" or "YYYY-MM-DD HH:MM UTC".
void profiles_format_last_played(uint64_t unix_seconds, char *out, size_t out_sz);
bool profiles_set_ram(ProfileStore *s, int index, int ram_mb);
bool profiles_set_jvm_args(ProfileStore *s, int index, const char *args,
                           char *err, size_t err_sz);
bool profiles_valid_resolution(int height);
int profiles_resolution_width(int height);
const char *profiles_resolution_name(int height);
const char *profiles_resolution_label(int height);
int profiles_resolution_from_name(const char *name);
int profiles_next_resolution(int current);
bool profiles_set_resolution(ProfileStore *s, int index, int height);

// Bounded profile accent colors persisted as color=<name>|<token> lines in
// launch_profiles.cfg (non-default only; old configs default to blue).
bool profiles_valid_color(int color_id);
const char *profiles_color_name(int color_id);  // "blue", ...; "" if invalid
const char *profiles_color_label(int color_id); // "Blue", ...; "Blue" fallback
int profiles_color_from_name(const char *name); // -1 if invalid
int profiles_next_color(int current);           // cycles 0..COUNT-1
bool profiles_set_color(ProfileStore *s, int index, int color_id);

// Per-profile graphics backend persisted as graphics=<name>|<vulkan|opengl>
// (non-default OpenGL only; old configs default to Vulkan, byte-identical).
bool profiles_valid_graphics_backend(int backend);
const char *profiles_graphics_backend_name(int backend);  // "vulkan"/"opengl"
const char *profiles_graphics_backend_label(int backend); // "Vulkan"/"OpenGL (Experimental)"
int profiles_graphics_backend_from_name(const char *name); // -1 invalid
int profiles_next_graphics_backend(int current);
bool profiles_set_graphics_backend(ProfileStore *s, int index, int backend);

// Per-profile performance preset persisted as performance=<name>|<preset>
// (non-default only; old configs and invalid saved values default to Balanced).
bool profiles_valid_performance(int performance);
const char *profiles_performance_name(int performance);  // low/balanced/far/keep
const char *profiles_performance_label(int performance); // Low/Balanced/Far/Keep my own
int profiles_performance_from_name(const char *name);    // -1 if invalid
int profiles_next_performance(int current);              // cycle Low/Balanced/Far/Keep
bool profiles_set_performance(ProfileStore *s, int index, int performance);

// Per-profile opt-in "Online skins (needs internet)" setting, persisted as
// online_skins=<name>|<off|on> (default off omitted; old configs default off).
bool profiles_valid_online_skins(int enabled);
const char *profiles_online_skins_name(int enabled);  // "off"/"on"
const char *profiles_online_skins_label(int enabled); // "Off"/"On"
int profiles_online_skins_from_name(const char *name); // -1 if invalid
int profiles_next_online_skins(int current);           // Off <-> On
bool profiles_set_online_skins(ProfileStore *s, int index, int enabled);

// Per-profile Experimental "Native controller (mods)" setting, persisted as
// native_controller=<name>|<off|on> (default off omitted; old configs default
// off). Only applied when a launch uses exact 1.21.11.
bool profiles_valid_native_controller(int enabled);
const char *profiles_native_controller_name(int enabled);  // "off"/"on"
const char *profiles_native_controller_label(int enabled); // "Off"/"On"
int profiles_native_controller_from_name(const char *name); // -1 if invalid
int profiles_next_native_controller(int current);           // Off <-> On
bool profiles_set_native_controller(ProfileStore *s, int index, int enabled);

// Rename/delete profile metadata. Renaming does not touch disk folders by
// itself; callers validate/mutate a copy then use profiles_move_game_dir()
// before saving. Deleting removes config only (never worlds/screenshots) and
// records a tombstone when no remaining profile uses that version. The last
// remaining profile cannot be removed.
bool profiles_rename(ProfileStore *s, int index, const char *new_name,
                     char *err, size_t err_sz);
bool profiles_remove(ProfileStore *s, int index);
// One-time migration of existing profile game folders (directories 0777,
// launcher-created files 0666) with symlink-safe path validation. Writes
// stamp_path only after the migration succeeds; *migrated_out is true when it
// ran and stamped.
bool profiles_migrate_permissions(const char *data_root, const ProfileStore *s,
                                  const char *stamp_path, bool *migrated_out,
                                  char *err, size_t err_sz);
bool profiles_is_tombstoned(const ProfileStore *s, const char *version);
bool profiles_clear_tombstone(ProfileStore *s, const char *version);
bool profiles_add_tombstone(ProfileStore *s, const char *version);
// Root-aware game-dir helper (profiles_game_dir uses "/data/tessel").
bool profiles_game_dir_in(const char *data_root, const LaunchProfile *p,
                          char *out, size_t out_sz);
bool profiles_move_game_dir(const char *data_root, const LaunchProfile *old_p,
                            const LaunchProfile *new_p, char *err, size_t err_sz);
