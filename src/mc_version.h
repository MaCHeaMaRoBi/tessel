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

// Legacy version launch metadata (minecraftArguments string form used by
// LWJGL 2 era versions 1.6.4-1.12.2).
#define MC_LAUNCH_MAIN_CLASS_MAX 256
#define MC_LAUNCH_ARGUMENTS_MAX 8192
struct McLaunchMetadata {
    char main_class[MC_LAUNCH_MAIN_CLASS_MAX];
    char minecraft_arguments[MC_LAUNCH_ARGUMENTS_MAX];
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

// True for 26.2/26.2.x plus 26.3-snapshot-1..3, the LWJGL 3.4.1 GLFW clients
// that require the Vulkan (GLFWVulkan) backend.
bool mc_version_id_uses_glfw341_vulkan(const char *version_id);

// True when launching this version must pass --graphicsBackend vulkan to
// override the game's options/unclean-startup backend reset: the 26.2 family,
// 26.3-snapshot-1..3, and the 26.3 Modern SDL family (26.3 release, 26.3.x,
// pre-releases, release candidates and snapshots 4+).
bool mc_version_id_requires_vulkan_launch_arg(const char *version_id);

// True for versions where the Modern SDL client has a working optional
// OpenGL backend in Tessel (currently exact 26.4.1 only). Every other
// version keeps its existing backend selection/default unchanged.
bool mc_version_id_opengl_backend_viable(const char *version_id);

// True for versions whose offline client code has been checked for the
// opt-in online-skins path (omitting --offlineDeveloperMode so Minecraft can
// load Services public keys for skins). Currently exact 1.21.11 and 26.4.1.
bool mc_version_id_supports_online_skins(const char *version_id);

// True for the first native-controller target (exact 1.21.11 only, Fabric
// Legacy4J). The per-profile Native controller (mods) row is hidden elsewhere.
bool mc_version_id_supports_native_controller(const char *version_id);

// Exact pre-1.6 release IDs (1.0 through 1.5.2) that use the legacy
// LaunchWrapper/Applet path, pre-1.6 resources and LWJGL 2.9.0.
bool mc_version_is_pre_1_6_release(const char *version_id);

// Classifies which PS4 native set a version JSON can use. Pure host-testable
// helper: classification is conservative and driven by the version JSON's
// allowed Linux x86_64 LWJGL core version and windowing module
// (org.lwjgl:lwjgl-sdl vs org.lwjgl:lwjgl-glfw). Ambiguous windowing metadata
// is never mapped. Unsupported LWJGL 3 / LWJGL 2 versions are reported
// explicitly rather than falling back to the modern SDL3 PRX set.
enum McNativePlan {
    MC_NATIVE_LEGACY_322 = 0,       // exact LWJGL 3.2.2 -> natives-lwjgl/3.2.2
    MC_NATIVE_MODERN_SDL,           // LWJGL 3.4.x with org.lwjgl:lwjgl-sdl -> natives
    MC_NATIVE_GLFW_316,             // exact LWJGL 3.1.6 + lwjgl-glfw -> natives-lwjgl/3.1.6
    MC_NATIVE_GLFW_321,             // exact LWJGL 3.2.1 + lwjgl-glfw -> natives-lwjgl/3.2.1
    MC_NATIVE_GLFW_331,             // exact LWJGL 3.3.1 + lwjgl-glfw -> natives-lwjgl/3.3.1
    MC_NATIVE_GLFW_332,             // exact LWJGL 3.3.2 + lwjgl-glfw -> natives-lwjgl/3.3.2
    MC_NATIVE_GLFW_333,             // exact LWJGL 3.3.3 + lwjgl-glfw -> natives-lwjgl/3.3.3
    MC_NATIVE_GLFW_341,             // exact LWJGL 3.4.1 + lwjgl-glfw (26.1 OpenGL / 26.2 Vulkan) -> natives-lwjgl/3.4.1
    MC_NATIVE_LWJGL2,               // LWJGL 2.9.x 1.6.4-1.12.2 numeric releases -> natives-lwjgl/2.9.x
    MC_NATIVE_UNSUPPORTED_LWJGL2,   // other LWJGL 2 / old snapshots/pre-releases
    MC_NATIVE_UNSUPPORTED_GLFW,     // other GLFW-based LWJGL 3 families
    MC_NATIVE_UNSUPPORTED_UNKNOWN
};

struct McNativeClassification {
    McNativePlan plan;
    char lwjgl_version[64];         // org.lwjgl:lwjgl version (empty if none)
    char windowing[8];              // "sdl", "glfw", "both" or ""
};

// Classifies a version JSON. Returns false only for missing/invalid JSON or
// output pointer; classification of valid JSON always yields a plan.
bool version_native_classify(const char *json, McNativeClassification *out);
McNativePlan version_native_plan(const char *json);
bool mc_native_plan_supported(McNativePlan plan);
// Supported LWJGL 3 plans can follow the profile's launch resolution (window
// dimensions and EGL scan-out env); legacy LWJGL 2/pre-1.6 stay at 1080p.
bool mc_native_plan_uses_lwjgl3(McNativePlan plan);
const char *mc_native_plan_name(McNativePlan plan);
const char *mc_native_plan_set_id(McNativePlan plan);
const char *mc_native_plan_label(McNativePlan plan);
// Writes the native library directory for a supported plan below natives_root
// (e.g. "/data/tessel/natives" -> "/data/tessel/natives" for modern SDL or
// "/data/tessel/natives-lwjgl/3.3.3" for GLFW 3.3.3). Returns false for
// unsupported plans, bad arguments or path overflow.
bool mc_native_plan_dir(McNativePlan plan, const char *natives_root,
                        char *out, size_t out_sz);
// Builds a short user-facing footer message for an unsupported plan. Always
// includes the literal wording "not supported yet".
void mc_native_unsupported_status(const char *version_id,
                                  const McNativeClassification *info,
                                  char *out, size_t out_sz);

// Authoritative list of PS4 hardware-confirmed Minecraft versions.
// Keep this list in sync with README.md: 26.4.1, 26.3, 1.16.5, 1.13.2,
// 1.14.2, 1.20.1, 1.20.4, 1.21.11, 24w03a, 1.20.5, 1.18.2, 1.19.4,
// 1.14 Pre-Release 3, 1.14.3-pre1, 26.1-snapshot-7, 26.1, 26.2, 1.12.2,
// 1.7.10, 1.6.4, 1.5.2, 1.4.7, 1.3.2, 1.2.5, 1.1, 1.0,
// 26.3-snapshot-1, 26.3-snapshot-2, 26.3-snapshot-3. Versions that
// are mapped to a supported native family but are not in this list are reported
// as Experimental, never Confirmed.
extern const char *const MC_CONFIRMED_VERSIONS[];
extern const size_t MC_CONFIRMED_VERSION_COUNT;

enum McVersionStatus {
    MC_VERSION_STATUS_CONFIRMED = 0,  // exact hardware-confirmed version
    MC_VERSION_STATUS_EXPERIMENTAL,   // mapped family, not hardware-confirmed
    MC_VERSION_STATUS_NOT_SUPPORTED   // unmapped/ambiguous/unsupported family
};

bool mc_version_is_confirmed(const char *id);
// True when a manifest entry should be visible in the Versions UI for the
// current Show snapshots preference (default hides snapshot entries only).
bool mc_version_visible_for_ui(const char *type, bool show_snapshots);
// Conservative manifest-only family estimate for a Mojang version ID/type.
// Mirrors the native-family ranges used by version_native_classify() without
// needing the version JSON; unknown/ambiguous IDs never map to a supported set.
McNativePlan mc_version_id_plan_estimate(const char *id, const char *type);
// Classifies with an already-parsed native plan: unsupported plans are Not
// supported yet; supported plans are Confirmed only for the exact list above.
McVersionStatus mc_version_status_from_plan(const char *id, McNativePlan plan);
// Classifies a manifest entry or profile version ID/type (type may be NULL for
// profiles). Only exact IDs in MC_CONFIRMED_VERSIONS can be Confirmed.
McVersionStatus mc_version_status_for_id(const char *id, const char *type);
const char *mc_version_status_label(McVersionStatus status);
// Writes a single-line experimental launch warning (starts with
// "Experimental:" and includes the version id). Returns true when written;
// returns false and clears out for non-experimental/invalid inputs.
bool mc_version_experimental_warning(const char *version_id,
                                     char *out, size_t out_sz);

// Parses what a Linux x86_64 client install needs from a version JSON:
// allowed library artifacts (rules evaluated for linux x86_64), the asset
// index, and the optional log4j config. Returns false if the JSON is invalid
// or required fields are missing.
bool version_plan_parse(const char *json, McLibrary *libs, int max_libs, int *nlibs,
                        McAssetIndex *ai, McLogConfig *log, bool *has_log);

// Parses legacy version JSON mainClass and minecraftArguments strings.
bool version_launch_metadata_parse(const char *json, McLaunchMetadata *out);

// Parses an asset index JSON's virtual/map_to_resources flags. Returns true
// when the index needs a materialized key tree ("virtual": true or
// "map_to_resources": true) or false otherwise. virtual_out defaults false.
bool version_asset_index_virtual(const char *json, bool *virtual_out);

// One asset-index object with its logical key, used for virtual asset
// materialization/verification (legacy asset index "virtual": true).
struct McVirtualAsset {
    char key[256];
    char hash[41];
    long long size;
};

// Validates an asset-index object key for safe relative file layout.
bool mc_asset_key_valid(const char *key);

// Parses asset index objects (keys + hash/size) with safe relative key
// validation for virtual asset trees.
bool asset_index_virtual_entries_parse(const char *json, McVirtualAsset *out,
                                       int max, int *count,
                                       bool *virtual_out);

// Parses assets index `objects` map into (hash, size) entries.
bool asset_index_parse(const char *json, McAssetObject *out, int max, int *count);
