#pragma once

#include <stddef.h>

// Bounded parser for Minecraft's gzip-compressed level.dat NBT metadata.
// Only Data.LevelName and Data.LastPlayed are needed by the launcher.
#define WORLD_LEVEL_NAME_MAX 128
#define WORLD_LEVEL_MAX_INPUT (1024u * 1024u)
#define WORLD_LEVEL_MAX_OUTPUT (256u * 1024u)

struct WorldLevelMeta {
    char name[WORLD_LEVEL_NAME_MAX];
    long long last_played_ms;
    bool has_name;
    bool has_last_played;
};

// Pure parser for an in-memory gzip stream containing NBT. Always initializes
// *out. Returns true when a valid gzip stream with an NBT root compound was
// parsed, even if Data or the metadata tags were absent.
bool world_level_parse(const unsigned char *data, size_t len, WorldLevelMeta *out);

// Reads and parses <world_dir>/level.dat (regular file only, no symlink
// following, seek-based size cap). Returns false with *out initialized on any
// missing/corrupt/oversized input.
bool world_level_read(const char *world_dir, WorldLevelMeta *out);
