#pragma once

#include <cstddef>
#include <string>
#include <vector>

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

struct McLaunchSpec {
    std::vector<std::string> jvm_opts;
    std::vector<std::string> game_args;
};

// Builds JVM options and net.minecraft.client.main.Main arguments.
void mc_launch_spec(const McAccount *acct, const char *version_id,
                    const char *asset_index, const char *classpath,
                    const char *game_dir, const char *assets_dir,
                    const char *natives_dir, const char *tmp_dir,
                    McLaunchSpec *out, bool offline_mode);

// Applies the PS4 performance profile to options.txt while preserving all
// Fancy visual toggles (AO, fancy clouds/leaves, fog, shadows, particles,
// mipmaps, filtering). Missing options.txt is not an error; the game creates
// one and the next launch patches it.
bool mc_options_apply_perf(const char *path, char *err, size_t err_sz);
