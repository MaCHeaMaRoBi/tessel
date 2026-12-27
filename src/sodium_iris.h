#pragma once

#include <stddef.h>

// Pure, host-testable support policy for the one-tap "Install Sodium + Iris"
// operation on Tessel's OpenGL layer. Pinned Modrinth version IDs/numbers come
// from the Round-9 audit; the Modrinth worker re-validates each exact pinned
// version against the API before downloading anything.

#define SODIUM_IRIS_FABRIC_API_PROJECT_ID "P7dR8mSH"
#define SODIUM_IRIS_FABRIC_API_SLUG "fabric-api"
#define SODIUM_IRIS_FABRIC_API_TITLE "Fabric API"
#define SODIUM_IRIS_SODIUM_PROJECT_ID "AANobbMI"
#define SODIUM_IRIS_SODIUM_SLUG "sodium"
#define SODIUM_IRIS_SODIUM_TITLE "Sodium"
#define SODIUM_IRIS_IRIS_PROJECT_ID "YL57xq9U"
#define SODIUM_IRIS_IRIS_SLUG "iris"
#define SODIUM_IRIS_IRIS_TITLE "Iris"

#define SODIUM_IRIS_RAM_RECOMMENDED 1024
#define SODIUM_IRIS_RAM_MINIMUM 1024

enum SodiumIrisSupport {
    SODIUM_IRIS_SUPPORTED = 0,
    SODIUM_IRIS_NEEDS_FABRIC,
    SODIUM_IRIS_UNSUPPORTED_VULKAN,
    SODIUM_IRIS_UNSUPPORTED_NO_BUILD,
    SODIUM_IRIS_UNSUPPORTED_INVALID,
};

enum SodiumIrisRamAdvice {
    SODIUM_IRIS_RAM_OK = 0,
    SODIUM_IRIS_RAM_BELOW_RECOMMENDED,
    SODIUM_IRIS_RAM_TOO_LOW,
    SODIUM_IRIS_RAM_TOO_HIGH,
};

enum SodiumIrisJarKind {
    SODIUM_IRIS_JAR_NONE = 0,
    SODIUM_IRIS_JAR_FABRIC_API,
    SODIUM_IRIS_JAR_SODIUM,
    SODIUM_IRIS_JAR_IRIS,
};

struct SodiumIrisPinned {
    const char *mc_version;
    const char *fabric_api_version_id;
    const char *fabric_api_version_number; // exact Modrinth API version_number
    const char *fabric_api_display;        // user-facing version
    const char *sodium_version_id;
    const char *sodium_version_number;
    const char *sodium_display;
    const char *iris_version_id;
    const char *iris_version_number;
    const char *iris_display;
};

// Exact supported Minecraft version table (enabled for one-tap install).
int sodium_iris_pin_count(void);
const SodiumIrisPinned *sodium_iris_pin_at(int index);
const SodiumIrisPinned *sodium_iris_pin(const char *mc_version);
bool sodium_iris_is_supported_version(const char *mc_version);

// True for versions Tessel launches exclusively on the Vulkan backend
// (26.2/26.3 and 26.4 family except an OpenGL-viable 26.4.1). These are
// marked "Not supported for shaders".
bool sodium_iris_is_vulkan_version(const char *mc_version);
// True when the pinned version requires the profile's opt-in OpenGL backend
// (currently 26.4.1); the installer sets/confirms that backend before mods.
bool sodium_iris_requires_opengl_backend(const char *mc_version);

// Gates the one-tap action. Reasons are short user-facing sentences.
SodiumIrisSupport sodium_iris_support(const char *mc_version, bool is_fabric,
                                      char *reason, size_t reason_sz);

// Profile RAM suggestion: 1024 MB recommended (safer with Mesa shader
// compilation + Vulkan arena); 512/768 MB are too low and 1280+ MB risks OOM.
SodiumIrisRamAdvice sodium_iris_ram_advice(int ram_mb);
// True when the install confirmation page should explicitly offer raising
// the profile RAM to SODIUM_IRIS_RAM_MINIMUM (1024 MB). Never applied
// silently; the user chooses on the confirmation page.
bool sodium_iris_should_offer_ram_raise(int ram_mb);

// Filename-based conflict classification for existing user mods. Recognizes
// official Fabric API, Sodium and Iris jar names without touching disk.
SodiumIrisJarKind sodium_iris_jar_kind(const char *filename);
const char *sodium_iris_jar_kind_label(SodiumIrisJarKind kind);
// True when `filename` is another jar of a managed project (different from
// `planned_filename`, compared case-insensitively) and must not be replaced.
bool sodium_iris_jar_conflicts(const char *filename,
                               const char *planned_filename);
