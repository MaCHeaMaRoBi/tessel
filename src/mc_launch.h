#pragma once

#include <cstddef>
#include <string>
#include <vector>
#include "mc_version.h"

// Pure launch helpers for the official Minecraft: Java Edition client.
// Host-testable: no Orbis headers here.

struct McAccount {
    char name[64];
    char id[64];
    char access_token[8192];
    char xuid[64];
    char client_id[128];
};

// Parses /data/tessel/account.json: name, id and mc_access_token are required;
// xuid and clientId are optional. Never logs or returns token contents in errors.
bool mc_account_parse(const char *json, McAccount *out);
bool mc_account_load(const char *path, McAccount *out, char *err, size_t err_sz);
void mc_account_clear(McAccount *a);

// Recursively collects *.jar under libs_dir (excluding *-natives-*.jar), appends
// client_jar, and returns the ':'-separated Java classpath.
bool mc_classpath_build(const char *libs_dir, const char *client_jar,
                        std::string *out, char *err, size_t err_sz);

// Version-aware classpath: reads version_json_path, takes only the allowed
// Linux x86_64 library artifacts listed by that version (in JSON order), checks
// each exists under libs_dir, and appends client_jar. Keeps multiple installed
// versions from conflicting in their shared libraries directory.
bool mc_classpath_build_version(const char *libs_dir, const char *version_json_path,
                                const char *client_jar, std::string *out,
                                char *err, size_t err_sz);

struct McLaunchSpec {
    std::string main_class; // defaults to net.minecraft.client.main.Main
    std::vector<std::string> jvm_opts;
    std::vector<std::string> game_args;
};

// Builds JVM options and net.minecraft.client.main.Main arguments.
// ram_mb (512..1536) selects -Xmx; 0/invalid keeps the default 1024M.
// profile_jvm_args is a validated whitespace-separated option list inserted
// after the base options and before launcher-required classpath/path options.
void mc_launch_spec(const McAccount *acct, const char *version_id,
                    const char *asset_index, const char *classpath,
                    const char *game_dir, const char *assets_dir,
                    const char *natives_dir, const char *tmp_dir,
                    McLaunchSpec *out, bool offline_mode,
                    int ram_mb = 0, const char *profile_jvm_args = NULL);

// Validates and tokenizes per-profile extra JVM options (shared with
// profiles config validation).
bool mc_launch_parse_jvm_args(const char *args, std::vector<std::string> *out,
                              char *err, size_t err_sz);

// Applies the PS4 performance profile to options.txt while preserving all
// Fancy visual toggles (AO, fancy clouds/leaves, fog, shadows, particles,
// mipmaps, filtering). Missing options.txt is not an error; the game creates
// one and the next launch patches it. The default modern SDL plan (and the
// hardware-confirmed legacy 3.2.2 set) keeps preferredGraphicsBackend=vulkan;
// experimental GLFW plans (including MC_NATIVE_GLFW_341 / 26.1-stage GLFW 3.4.1)
// select opengl so they try the GLFW/OpenGL path. version_id is optional and
// ignored in Stage A; it is reserved for Stage B so MC_NATIVE_GLFW_341 can
// select Vulkan for 26.2 while keeping 26.1 on OpenGL without a new plan.
bool mc_options_apply_perf(const char *path, char *err, size_t err_sz,
                           McNativePlan plan = MC_NATIVE_MODERN_SDL,
                           const char *version_id = NULL);
