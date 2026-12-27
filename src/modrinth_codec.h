#pragma once

#include <stddef.h>

// Pure, host-testable Modrinth API JSON parsers, filters, URL builders and
// required-dependency resolver. No Orbis/HTTP headers.

#define MODRINTH_API_BASE "https://api.modrinth.com/v2"
#define MODRINTH_MAX_QUERY 192
#define MODRINTH_MAX_SEARCH_HITS 20
#define MODRINTH_MAX_VERSIONS 48
#define MODRINTH_MAX_GAME_VERSIONS 128
#define MODRINTH_MAX_LOADERS 16
#define MODRINTH_MAX_FILES 8
#define MODRINTH_MAX_ENVIRONMENTS 8
#define MODRINTH_ENVIRONMENT_MAX 40
#define MODRINTH_MAX_JSON_BYTES (4u * 1024u * 1024u)
#define MODRINTH_MAX_DEPS 16
#define MODRINTH_MAX_RESOLVED_VERSIONS 12
#define MODRINTH_MAX_WARNINGS 5
#define MODRINTH_WARNING_LEN 160

enum ModrinthProjectType {
    MODRINTH_TYPE_MOD = 0,
    MODRINTH_TYPE_SHADER = 1,
    MODRINTH_TYPE_RESOURCEPACK = 2,
};

struct ModrinthSearchHit {
    char project_id[32];
    char slug[64];
    char title[128];
    char description[192];
    char project_type[16];
    char client_side[16]; // deprecated API field; may be empty
    char environment[MODRINTH_MAX_ENVIRONMENTS][MODRINTH_ENVIRONMENT_MAX];
    int n_environments;
    unsigned long long downloads;
};

struct ModrinthFile {
    char url[512];
    char filename[192];
    char sha512[129]; // required (128 hex chars)
    char sha1[41];    // optional ("" when absent)
    long long size;   // > 0 and <= TESSEL_HTTP_MAX_DOWNLOAD_BYTES
    bool primary;
};

struct ModrinthDependency {
    char version_id[32]; // empty when null/absent
    char project_id[32]; // empty when null/absent
    char dependency_type[24];
};

struct ModrinthVersion {
    char id[32];
    char project_id[32];
    char version_number[64];
    char version_type[16];
    char status[16];
    char date_published[40];
    char environment[MODRINTH_ENVIRONMENT_MAX];
    char game_versions[MODRINTH_MAX_GAME_VERSIONS][24];
    int n_game_versions;
    char loaders[MODRINTH_MAX_LOADERS][24];
    int n_loaders;
    ModrinthFile files[MODRINTH_MAX_FILES];
    int n_files;
    ModrinthDependency deps[MODRINTH_MAX_DEPS];
    int n_deps;
};

typedef bool (*ModrinthFetchVersionFn)(const char *version_id,
                                       ModrinthVersion *out, void *ctx,
                                       char *err, size_t err_sz);
typedef bool (*ModrinthFetchProjectVersionsFn)(const char *project_id,
                                               ModrinthVersion *out, int max,
                                               int *count, void *ctx,
                                               char *err, size_t err_sz);

struct ModrinthResolvedSet {
    ModrinthVersion items[MODRINTH_MAX_RESOLVED_VERSIONS];
    ModrinthProjectType types[MODRINTH_MAX_RESOLVED_VERSIONS];
    int count;
    int skipped_optional;
    int skipped_embedded;
    int skipped_incompatible;
    char warnings[MODRINTH_MAX_WARNINGS][MODRINTH_WARNING_LEN];
    int warning_count;
};

const char *modrinth_type_api_name(ModrinthProjectType type);
const char *modrinth_type_dir(ModrinthProjectType type);
const char *modrinth_type_label(ModrinthProjectType type);
bool modrinth_type_from_label(const char *label, ModrinthProjectType *out);
bool modrinth_type_valid(ModrinthProjectType type);

// Safe API identifiers and single-component destination filenames.
bool modrinth_id_valid(const char *id);
bool modrinth_safe_filename(const char *name, ModrinthProjectType type);
bool modrinth_hex_valid(const char *hex, size_t len);

// Client-side support filtering. Explicit server-only environments/legacy
// client_side values are rejected; legacy client-side values and unknown
// environments on client-tagged projects are accepted.
bool modrinth_environment_client_supported(const char *env);
bool modrinth_client_fields_supported(const char *client_side,
                                      const char *const *envs, int nenvs);
bool modrinth_search_hit_client_supported(const ModrinthSearchHit *hit);

// Strict JSON parsing (bounded, no embedded NUL/trailing garbage).
bool modrinth_parse_search(const char *json, size_t json_len,
                           ModrinthSearchHit *out, int max, int *count);
bool modrinth_parse_version(const char *json, size_t json_len,
                            ModrinthVersion *out);
bool modrinth_parse_versions(const char *json, size_t json_len,
                             ModrinthVersion *out, int max, int *count);

// Profile compatibility: listed status, exact Minecraft version, loader policy
// (mods: Fabric; shaders: iris with Fabric profile; resource packs: any profile
// by exact game version) and client-side support.
bool modrinth_version_matches(const ModrinthVersion *v, const char *mc_version,
                              ModrinthProjectType type, bool is_fabric);
bool modrinth_version_compatible(const ModrinthVersion *v,
                                 const char *mc_version,
                                 ModrinthProjectType type, bool is_fabric);
// Stricter check for pinned one-tap installs: exact id/project/API
// version_number, release, listed, exact MC version and Fabric loader.
bool modrinth_version_matches_pin(const ModrinthVersion *v,
                                  const char *project_id,
                                  const char *version_id,
                                  const char *version_number,
                                  const char *mc_version);
// Detailed variants of the compatibility/pin checks. They return the same
// boolean result and, when reason/reason_sz are non-empty, write a short
// user-facing message naming the failed check and offending value (for
// example environment, loader, game version or version number).
bool modrinth_version_check_compatible(const ModrinthVersion *v,
                                       const char *mc_version,
                                       ModrinthProjectType type,
                                       bool is_fabric, char *reason,
                                       size_t reason_sz);
bool modrinth_version_check_pin(const ModrinthVersion *v,
                                const char *project_id,
                                const char *version_id,
                                const char *version_number,
                                const char *mc_version, char *reason,
                                size_t reason_sz);
// Rewrites every required dependency targeting project_id to the exact pinned
// project_id/version_id. Returns true when at least one dependency matched.
bool modrinth_pin_required_dependency(ModrinthVersion *v,
                                      const char *project_id,
                                      const char *version_id);
int modrinth_best_version_index(const ModrinthVersion *versions, int count,
                                const char *mc_version,
                                ModrinthProjectType type, bool is_fabric);
bool modrinth_filter_versions(const ModrinthVersion *in, int in_count,
                              const char *mc_version,
                              ModrinthProjectType type, bool is_fabric,
                              ModrinthVersion *out, int max, int *count);
bool modrinth_pick_primary_file(const ModrinthVersion *v, ModrinthFile *out);

// URL builders (percent-encoded query/facets; validated against the separate
// Modrinth API allowlist).
bool modrinth_url_encode(const char *in, char *out, size_t out_sz);
bool modrinth_build_search_url(const char *query, ModrinthProjectType type,
                               const char *mc_version, bool is_fabric,
                               int limit, int offset, char *out,
                               size_t out_sz);
bool modrinth_build_project_versions_url(const char *project_id,
                                         ModrinthProjectType type,
                                         const char *mc_version,
                                         bool is_fabric, char *out,
                                         size_t out_sz);
bool modrinth_build_version_url(const char *version_id, char *out,
                                size_t out_sz);
bool modrinth_build_project_url(const char *project_id, char *out,
                                size_t out_sz);

// Resolves required dependencies recursively (cycles skipped, required-only,
// bounded). Callers supply fetch callbacks; dependency files are installed as
// mods (or resource packs when the root is a resource pack).
bool modrinth_resolve_dependencies(
    const ModrinthVersion *root, const char *mc_version,
    ModrinthProjectType root_type, bool is_fabric,
    ModrinthFetchVersionFn fetch_version,
    ModrinthFetchProjectVersionsFn fetch_project_versions, void *ctx,
    ModrinthResolvedSet *out, char *err, size_t err_sz);
