#ifndef TESSEL_PROFILE_PERMS_H
#define TESSEL_PROFILE_PERMS_H

#include <stddef.h>

// Permission policy for per-profile Minecraft game folders.
//
// Profile game folders and everything the launcher creates inside them are
// group/other writable so files can be managed over FTP:
//   directories -> 0777, launcher-created files -> 0666.
// All helpers validate lexical containment, reject symlinks in every path
// component, never follow links, and only use fs_util.h stat/mode helpers.
#define PROFILE_GAME_DIR_MODE 0777u
#define PROFILE_GAME_FILE_MODE 0666u
#define PROFILE_PERMS_STAMP_VERSION "1"

// True when rel is a non-empty safe relative path: no leading '/', no empty
// components, no "." or "..", no backslash/control chars and bounded length.
bool profile_perms_rel_safe(const char *rel);

// Lexical containment: root and path are normalized absolute paths (trailing
// slash on root accepted) and path equals root or is under root.
bool profile_perms_path_within(const char *root, const char *path);

// Validates game_dir is <data_root>/game or <data_root>/games/<safe-component>
// and that every existing component up to game_dir is a real directory, never
// a symlink. Missing profile folders are allowed so callers can create them.
bool profile_perms_game_root_valid(const char *data_root, const char *game_dir);

// Ensures the profile game folder (rel NULL/empty) or a safe descendant (e.g.
// "mods", "logs") exists as a real directory and has mode 0777. Missing
// components under the profile folder are created with 0777; existing real
// directories are tightened to 0777 via a no-follow directory fd. The
// <data_root>/games parent is created 0755 if missing but never chmodded.
bool profile_perms_ensure_dir(const char *data_root, const char *game_dir,
                              const char *rel, char *err, size_t err_sz);

// Validates a launcher-created file path relative to the profile game folder
// (e.g. "options.txt", "mods/fabric-api-1.0.jar"), ensures its parent
// directories are 0777, rejects symlink/non-regular existing targets, chmods an
// existing regular file to 0666, and returns the full path in out.
bool profile_perms_prepare_file(const char *data_root, const char *game_dir,
                                const char *rel, char *out, size_t out_sz,
                                char *err, size_t err_sz);

// Generic root-scoped operations used by shared restore/copy code. root must
// already exist as a real directory and may itself be chmodded only when
// chmod_existing is true and path == root. path must be lexically within root.
bool profile_perms_ensure_dir_under(const char *root, const char *path,
                                    unsigned mode, bool create_missing,
                                    bool chmod_existing, char *err,
                                    size_t err_sz);
bool profile_perms_chmod_file_under(const char *root, const char *path,
                                    unsigned mode, char *err, size_t err_sz);

// Recursively repairs one existing profile game folder without following
// symlinks: real directories -> 0777, and when chmod_files is true real regular
// files -> 0666. Symlinks and special files are skipped untouched. A missing
// profile folder is a successful no-op. Never touches paths above game_dir.
bool profile_perms_migrate_root(const char *data_root, const char *game_dir,
                                bool chmod_files, char *err, size_t err_sz);

// Migration stamp file helpers. Matches accepts only a no-follow regular file
// whose exact content is "<version>\n"; write is atomic via tessel temp file.
bool profile_perms_stamp_matches(const char *stamp_path, const char *version);
bool profile_perms_stamp_write(const char *stamp_path, const char *version);

#endif
