#pragma once

#include <stddef.h>

// Installed-files manifest kept inside each profile's game folder as
// .tessel-modrinth.json. Parsing/serialization and removal are host-testable;
// removal verifies path containment, non-symlink regular files and recorded
// SHA-512 (+SHA-1), size before unlinking anything.

#define MODRINTH_MANIFEST_NAME ".tessel-modrinth.json"
#define MODRINTH_MANIFEST_VERSION 1
#define MODRINTH_MANIFEST_MAX_FILES 64
#define MODRINTH_MANIFEST_MAX_BYTES (64u * 1024u)

struct ModrinthManifestEntry {
    char type[16]; // API type: mod, shader, resourcepack
    char project_id[32];
    char slug[64];
    char title[128];
    char version_id[32];
    char version_number[64];
    char relative_path[300]; // mods/<filename>, shaderpacks/..., resourcepacks/...
    char filename[192];
    char sha512[129];
    char sha1[41]; // optional ("" when absent)
    long long size;
    long long installed_utc;
    // True when an identical pre-existing user file was adopted as already
    // installed. Removing the manifest entry must never unlink such a file.
    bool user_file;
};

struct ModrinthManifest {
    ModrinthManifestEntry entries[MODRINTH_MANIFEST_MAX_FILES];
    int count;
};

typedef bool (*ModrinthCancelFn)(void *ctx);

void modrinth_manifest_init(ModrinthManifest *m);
bool modrinth_manifest_entry_validate(const ModrinthManifestEntry *e);
bool modrinth_manifest_validate(const ModrinthManifest *m);
int modrinth_manifest_find(const ModrinthManifest *m, const char *relative_path);
bool modrinth_manifest_upsert(ModrinthManifest *m,
                              const ModrinthManifestEntry *e);
bool modrinth_manifest_remove_at(ModrinthManifest *m, int index);

bool modrinth_manifest_parse(const char *json, size_t json_len,
                             ModrinthManifest *out);
bool modrinth_manifest_serialize(const ModrinthManifest *m, char **out,
                                 size_t *out_len);

// Builds <game_dir>/.tessel-modrinth.json.
bool modrinth_manifest_path(const char *game_dir, char *out, size_t out_sz);
// Verifies game_dir and an existing subdirectory are real directories (not
// symlinks). If `create` is true, creates the one-level subdirectory 0755.
bool modrinth_game_subdir(const char *game_dir, const char *subdir, bool create,
                          char *out, size_t out_sz, char *err,
                          size_t err_sz);

// Loads/saves the manifest with PS4-safe no-follow checks and atomic rename.
// Missing manifest returns true with an empty manifest and *exists=false.
bool modrinth_manifest_load_file(const char *path, ModrinthManifest *out,
                                 bool *exists, char *err, size_t err_sz);
bool modrinth_manifest_save_file(const char *path, const ModrinthManifest *m,
                                 char *err, size_t err_sz);

// Streams a regular non-symlink file through SHA-512 (and SHA-1 when
// `want_sha1` is non-empty), checking exact size and both digests.
bool modrinth_file_verify(const char *path, const char *want_sha512,
                          const char *want_sha1, long long want_size,
                          long long *actual_size, ModrinthCancelFn cancel,
                          void *cancel_ctx, char *err, size_t err_sz);

// Verifies and removes one manifest-owned file, then atomically rewrites the
// manifest in <game_dir>/.tessel-modrinth.json. Refuses modified, symlinked,
// non-regular or out-of-folder entries; never removes directories or files not
// owned by the manifest.
bool modrinth_remove_manifest_entry(const char *game_dir, ModrinthManifest *m,
                                    int index, ModrinthCancelFn cancel,
                                    void *cancel_ctx, char *err, size_t err_sz);
