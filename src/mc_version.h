#pragma once

#include <cstddef>

// Minecraft Java Edition version constant
#define MC_VERSION_ID "26.4.1"

// Pure parsers for Mojang's official piston-meta JSON. Host-testable.

struct McVersion {
    char id[64];
    char type[16];
    char url[256];
    char sha1[41];      // optional manifest v2 JSON digest (empty if absent)
    long long size;     // optional manifest v2 JSON size (0 if absent)
};

// Validates an identifier used as a filename/path component (version id,
// asset index id). Rejects empty/overlong values, path separators, "..",
// leading '.', control/non-ASCII characters and unsafe punctuation.
bool mc_id_valid(const char *id, size_t max_field_size);

struct McClientFile {
    char url[256];
    char sha1[41];
    long long size;
};

struct McLibrary {
    char path[256];
    char url[256];
    char sha1[41];
    long long size;
};

struct McAssetIndex {
    char id[64];
    char url[256];
    char sha1[41];
    long long size;
};

struct McLogConfig {
    char id[128];
    char url[256];
    char sha1[41];
    long long size;
};

struct McAssetObject {
    char hash[41];
    long long size;
};

// Parses version_manifest_v2.json's `versions` array.
bool manifest_parse(const char *json, McVersion *out, int max, int *count);

// Extracts downloads.client (url, sha1, size) from a version JSON.
bool version_client_parse(const char *json, McClientFile *out);

// Extracts assetIndex.id from a version JSON.
bool version_asset_index_id(const char *json, char *out, size_t sz);

// Extracts the allowed Linux x86_64 LWJGL version from a version JSON's
// org.lwjgl:lwjgl library entry (e.g. "3.2.2" or "3.4.3-mojang").
bool version_lwjgl_version(const char *json, char *out, size_t sz);

// Parses what a Linux x86_64 client install needs from a version JSON:
// allowed library artifacts (rules evaluated for linux x86_64), the asset
// index, and the optional log4j config. Returns false if the JSON is invalid
// or required fields are missing.
bool version_plan_parse(const char *json, McLibrary *libs, int max_libs, int *nlibs,
                        McAssetIndex *ai, McLogConfig *log, bool *has_log);

// Parses assets index `objects` map into (hash, size) entries.
bool asset_index_parse(const char *json, McAssetObject *out, int max, int *count);
