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

// Classifies which PS4 native set a version JSON can use. Pure host-testable
// helper: classification is conservative and only marks the verified legacy
// LWJGL 3.2.2 set and SDL3-based LWJGL 3.4.x clients as mapped; GLFW-based
// LWJGL 3 versions and LWJGL 2 are reported as unsupported categories rather
// than silently pretending the modern SDL3 PRX set is compatible.
enum McNativePlan {
    MC_NATIVE_LEGACY_322 = 0,       // exact LWJGL 3.2.2 -> natives-lwjgl/3.2.2
    MC_NATIVE_MODERN_SDL,           // LWJGL 3.4.x with org.lwjgl:lwjgl-sdl -> natives
    MC_NATIVE_UNSUPPORTED_LWJGL2,   // no LWJGL 3 entry (org.lwjgl.lwjgl:lwjgl:2.x)
    MC_NATIVE_UNSUPPORTED_GLFW,     // GLFW-based LWJGL 3 (no modern libglfw.so)
    MC_NATIVE_UNSUPPORTED_UNKNOWN
};
McNativePlan version_native_plan(const char *json);
const char *mc_native_plan_name(McNativePlan plan);

// Parses what a Linux x86_64 client install needs from a version JSON:
// allowed library artifacts (rules evaluated for linux x86_64), the asset
// index, and the optional log4j config. Returns false if the JSON is invalid
// or required fields are missing.
bool version_plan_parse(const char *json, McLibrary *libs, int max_libs, int *nlibs,
                        McAssetIndex *ai, McLogConfig *log, bool *has_log);

// Parses assets index `objects` map into (hash, size) entries.
bool asset_index_parse(const char *json, McAssetObject *out, int max, int *count);
