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

// Classifies pre-JVM launch failures that have a clear user action in the
// launcher. The UI shows guided status/page navigation for these instead of
// opening a crash report, so a missing account/profile or incomplete install
// is never presented as a Minecraft crash. Unknown/internal errors return
// MC_PREFLIGHT_NONE and keep the normal launch-failure report path.
enum McPreflightAction {
    MC_PREFLIGHT_NONE = 0,
    MC_PREFLIGHT_ACCOUNT,         // saved online account missing/unreadable
    MC_PREFLIGHT_OFFLINE_ACCOUNT, // local offline profile failed to load
    MC_PREFLIGHT_PROFILE,         // no valid launch profile / game folder
    MC_PREFLIGHT_FABRIC,          // Fabric install incomplete
    MC_PREFLIGHT_INSTALL          // game/native install incomplete
};

McPreflightAction mc_preflight_action_for_error(const char *error);
const char *mc_preflight_status_message(McPreflightAction action);

// Recursively collects *.jar under libs_dir (excluding *-natives-*.jar),
// prepends client_jar, and returns the ':'-separated Java classpath.
bool mc_classpath_build(const char *libs_dir, const char *client_jar,
                        std::string *out, char *err, size_t err_sz);

// Version-aware classpath: reads version_json_path, takes only the allowed
// Linux x86_64 library artifacts listed by that version (in JSON order), checks
// each exists under libs_dir, and prepends client_jar. Keeps multiple installed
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
// ram_mb (512..1536) selects -Xmx; 0/invalid keeps the default 768M.
// profile_jvm_args is a validated whitespace-separated option list inserted
// after the base options and before launcher-required classpath/path options.
// graphics_backend is 0 (default Vulkan/unchanged) or 1 (opt-in OpenGL for
// mc_version_id_opengl_backend_viable versions, currently 26.4.1 only).
// online_skins is 0 (default, byte-identical to 1.27) or 1; when 1 on an exact
// checked version (currently 1.21.11 and 26.4.1), an offline launch omits
// --offlineDeveloperMode so Minecraft can load Services public keys. The
// caller performs the background Mojang reachability check first; unsupported
// versions always keep --offlineDeveloperMode. Online launches are unchanged.
void mc_launch_spec(const McAccount *acct, const char *version_id,
                    const char *asset_index, const char *classpath,
                    const char *game_dir, const char *assets_dir,
                    const char *natives_dir, const char *tmp_dir,
                    McLaunchSpec *out, bool offline_mode,
                    int ram_mb = 0, const char *profile_jvm_args = NULL,
                    int graphics_backend = 0, int online_skins = 0);

// Selects the assets directory passed to the game: regular assets root, or
// <assets_root>/virtual/<asset_index_id> for an asset index with virtual:true.
bool mc_launch_assets_dir(const char *assets_root, const char *asset_index_id,
                          bool virtual_assets, char *out, size_t out_sz);

// Rewrites any sealed LWJGL 2 main jar on the ':'-separated classpath into an
// unsealed derived copy under tmp_dir and returns the adjusted classpath.
// Official jars stay unchanged on disk (and keep their SHA-1 verification);
// the derived copy only strips the manifest's package Sealed attribute so the
// owned compat jar can add classes in org.lwjgl / org.lwjgl.opengl.
bool mc_lwjgl2_unseal_classpath(const char *classpath, const char *tmp_dir,
                                std::string *out, char *err,
                                size_t err_sz);

// Legacy LWJGL 2 launch path (Minecraft 1.6.4-1.12.2): expands the version
// JSON minecraftArguments template and prepends the compat jar to the
// classpath. Returns false (with a short error) on malformed metadata or
// unknown template placeholders. Modern launches continue to use
// mc_launch_spec() unchanged.
bool mc_launch_spec_lwjgl2(const McAccount *acct, const char *version_id,
                           const char *asset_index, const char *classpath,
                           const char *game_dir, const char *assets_dir,
                           const char *natives_dir, const char *tmp_dir,
                           const McLaunchMetadata *meta, McLaunchSpec *out,
                           bool offline_mode, int ram_mb = 0,
                           const char *profile_jvm_args = NULL,
                           char *err = NULL, size_t err_sz = 0);

// Validates and tokenizes per-profile extra JVM options (shared with
// profiles config validation).
bool mc_launch_parse_jvm_args(const char *args, std::vector<std::string> *out,
                              char *err, size_t err_sz);

// Replaces/inserts the --width and --height launch arguments in out->game_args.
// Used by the per-profile resolution setting for both modern and legacy specs.
bool mc_launch_apply_resolution(McLaunchSpec *out, int width, int height);

// Applies the PS4 performance profile to options.txt while preserving all
// Fancy visual toggles (AO, fancy clouds/leaves, fog, shadows, particles,
// mipmaps, filtering). Missing options.txt is not an error; the game creates
// one and the next launch patches it. The default modern SDL plan (and the
// hardware-confirmed legacy 3.2.2 set) keeps preferredGraphicsBackend=vulkan;
// experimental GLFW plans (including MC_NATIVE_GLFW_341) select opengl so
// they try the GLFW/OpenGL path. For MC_NATIVE_GLFW_341, version_id selects
// the backend: 26.2 and its snapshots/pre-releases use Vulkan (GLFWVulkan),
// while 26.1 stays on OpenGL; NULL defaults to OpenGL. graphics_backend=1
// (per-profile opt-in) selects opengl only for OpenGL-viable 26.4.1;
// default 0 leaves every existing behavior byte-identical.
// performance_preset matches ProfilePerformance: 0 Balanced (render 6 /
// simulation 5, the default), 1 Low (render 4 / simulation 3), 2 Far (render
// 10 / simulation 8; can crash on PS4, especially Vulkan), 3 Keep my own
// (leave renderDistance/simulationDistance and legacy viewDistance untouched).
// Invalid values are treated as Balanced.
bool mc_options_apply_perf(const char *path, char *err, size_t err_sz,
                           McNativePlan plan = MC_NATIVE_MODERN_SDL,
                           const char *version_id = NULL,
                           int graphics_backend = 0,
                           int performance_preset = 0);

// Values written by mc_options_apply_perf for the two distance keys the
// launcher logs on success (pre-1.6 also receives these modern keys).
struct McOptionsPerfWritten {
    const char *render_key;
    const char *render_value;
    const char *sim_key;
    const char *sim_value;
};

bool mc_options_perf_written(const char *version_id,
                             McOptionsPerfWritten *out,
                             int performance_preset = 0);
