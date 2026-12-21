#pragma once

#include <stddef.h>

// Pure parsers/validators for Fabric Meta JSON and library metadata.
// Host-testable: no Orbis/HTTP headers.

#define FABRIC_MAX_LIBS 64
#define FABRIC_MAX_JVM_ARGS 16
#define FABRIC_MAX_JVM_ARG_LEN 256
#define FABRIC_API_VERSION_MAX 64
#define FABRIC_API_METADATA_URL \
    "https://maven.fabricmc.net/net/fabricmc/fabric-api/fabric-api/maven-metadata.xml"

struct FabricLibrary {
    char path[256]; // Maven-relative jar path, e.g. net/fabricmc/...jar
    char url[512];  // Full download URL (validated against the allowlist)
    char sha1[41];  // Empty if not supplied by profile JSON (use .sha1 sidecar)
    long long size; // 0 if not supplied by profile JSON
};

struct FabricProfile {
    char id[128];
    char inherits_from[64];
    char main_class[192];
    char jvm_args[FABRIC_MAX_JVM_ARGS][FABRIC_MAX_JVM_ARG_LEN];
    int n_jvm_args;
    FabricLibrary libs[FABRIC_MAX_LIBS];
    int n_libs;
};

// Safe relative path: no absolute path, backslash, control/non-ASCII chars,
// empty/"."/".." segments.
bool fabric_safe_rel_path(const char *p);

// Validates a Fabric loader version used as a path component (non-empty, no
// leading '.', ASCII alnum . _ - +, length < max_field_size).
bool fabric_loader_version_valid(const char *s, size_t max_field_size);

// Converts Maven coordinate group:artifact:version[:classifier] to a repository path.
bool fabric_maven_path(const char *name, char *out, size_t out_sz);

// Parses a Fabric /profile/json response. Every library URL is validated
// against the Fabric/Mojang HTTPS allowlist; invalid/malicious libraries fail
// the whole profile. The loader library entry may omit sha1/size; those fields
// are then left empty/0 and resolved by the installer via a .sha1 sidecar.
bool fabric_profile_parse(const char *json, FabricProfile *out);

// Picks the first stable loader version from /v2/versions/loader/<mc>, or the
// first loader entry if none is marked stable.
bool fabric_loader_pick(const char *json, char *out, size_t out_sz);

// Extracts the 40-hex SHA-1 from a Maven .sha1 sidecar response.
bool fabric_sha1_from_sidecar(const char *text, char *out, size_t out_sz);

// Fabric API artifact helpers (official maven.fabricmc.net repository only).
// A Fabric API version must be a numeric dotted version followed by an exact
// "+<mc_version>" suffix and must be safe as a single path/filename component.
bool fabric_api_version_valid(const char *version, const char *mc_version);

// Picks the highest numeric dotted Fabric API version from Maven metadata XML
// whose suffix exactly matches +mc_version. Ignores <latest>/<release> and
// metadata listing order.
bool fabric_api_version_pick(const char *metadata_xml, const char *mc_version,
                             char *out, size_t out_sz);

// Builds the official HTTPS jar URL and its .sha1 sidecar URL; both must pass
// the existing Fabric/Mojang download allowlist.
bool fabric_api_urls(const char *version, char *jar_url, size_t jar_sz,
                     char *sha1_url, size_t sha1_sz);

// Builds the mods/ destination filename "fabric-api-<version>.jar".
bool fabric_api_mod_filename(const char *version, char *out, size_t out_sz);

// True for a Fabric API jar filename ("fabric-api-*.jar", no path separators).
bool fabric_api_is_api_jar_name(const char *name);
