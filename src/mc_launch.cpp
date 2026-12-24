#include "mc_launch.h"
#include "fs_util.h"
#include "mc_version.h"
#include "profiles.h"
#include "cJSON.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef TESSEL_VERSION
#define TESSEL_VERSION "1.15"
#endif

static bool version_id_is_262(const char *version_id);

static void set_err(char *err, size_t sz, const char *msg) {
    if (err && sz) snprintf(err, sz, "%s", msg);
}

static bool text_ok(const char *s) {
    if (!s) return false;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        if (*p < 0x20 || *p == 0x7f) return false;
    }
    return true;
}

static bool json_req(const cJSON *root, const char *key, char *out, size_t sz) {
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(root, key);
    if (!cJSON_IsString(v) || !v->valuestring || v->valuestring[0] == '\0') return false;
    size_t n = strlen(v->valuestring);
    if (n >= sz || !text_ok(v->valuestring)) return false;
    memcpy(out, v->valuestring, n + 1);
    return true;
}

static bool json_opt(const cJSON *root, const char *key, char *out, size_t sz) {
    out[0] = '\0';
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(root, key);
    if (!v || cJSON_IsNull(v)) return true;
    if (!cJSON_IsString(v) || !v->valuestring) return false;
    size_t n = strlen(v->valuestring);
    if (n >= sz || !text_ok(v->valuestring)) return false;
    memcpy(out, v->valuestring, n + 1);
    return true;
}

bool mc_account_parse(const char *json, McAccount *out) {
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    if (!json) return false;
    cJSON *root = cJSON_Parse(json);
    if (!root || !cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return false;
    }
    bool ok = json_req(root, "name", out->name, sizeof(out->name)) &&
              json_req(root, "id", out->id, sizeof(out->id)) &&
              json_req(root, "mc_access_token", out->access_token, sizeof(out->access_token)) &&
              json_opt(root, "xuid", out->xuid, sizeof(out->xuid)) &&
              json_opt(root, "clientId", out->client_id, sizeof(out->client_id));
    cJSON_Delete(root);
    if (!ok) {
        mc_account_clear(out);
        return false;
    }
    return true;
}

bool mc_account_load(const char *path, McAccount *out, char *err, size_t err_sz) {
    if (!out) {
        set_err(err, err_sz, "account output missing");
        return false;
    }
    memset(out, 0, sizeof(*out));
    if (!path || !path[0]) {
        set_err(err, err_sz, "account.json path missing");
        return false;
    }
    FILE *f = fopen(path, "rb");
    if (!f) {
        set_err(err, err_sz, "no saved account; sign in first");
        return false;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        set_err(err, err_sz, "account.json unreadable");
        return false;
    }
    long sz = ftell(f);
    if (sz <= 0 || sz > 1024 * 1024) {
        fclose(f);
        set_err(err, err_sz, "account.json unreadable");
        return false;
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        set_err(err, err_sz, "account.json unreadable");
        return false;
    }
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) {
        fclose(f);
        set_err(err, err_sz, "out of memory reading account.json");
        return false;
    }
    size_t n = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[n] = '\0';
    bool ok = (n == (size_t)sz) && mc_account_parse(buf, out);
    memset(buf, 0, (size_t)sz + 1);
    free(buf);
    if (!ok) {
        set_err(err, err_sz, "account.json invalid; sign in again");
        return false;
    }
    return true;
}

void mc_account_clear(McAccount *a) {
    if (a) memset(a, 0, sizeof(*a));
}

static bool ends_with(const char *s, const char *suffix) {
    size_t n = strlen(s), m = strlen(suffix);
    return n >= m && strcmp(s + n - m, suffix) == 0;
}

static bool is_native_jar(const char *base) {
    return ends_with(base, ".jar") && strstr(base, "-natives-") != NULL;
}

static void scan_jars(const std::string &dir, int depth, std::vector<std::string> &jars) {
    if (depth > 16) return;
    DIR *d = opendir(dir.c_str());
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
        std::string full = dir + "/" + e->d_name;
        unsigned char type = e->d_type;
        if (type == DT_UNKNOWN) {
            unsigned short mode = 0;
            if (!tessel_lstat_mode(full.c_str(), &mode)) continue;
            if (S_ISDIR((mode_t)mode)) type = DT_DIR;
            else if (S_ISREG((mode_t)mode)) type = DT_REG;
        }
        if (type == DT_DIR) {
            scan_jars(full, depth + 1, jars);
        } else if (type == DT_REG) {
            if (ends_with(e->d_name, ".jar") && !is_native_jar(e->d_name)) {
                jars.push_back(full);
            }
        }
    }
    closedir(d);
}

bool mc_classpath_build(const char *libs_dir, const char *client_jar,
                        std::string *out, char *err, size_t err_sz) {
    if (!out) {
        set_err(err, err_sz, "classpath output missing");
        return false;
    }
    out->clear();
    if (!libs_dir || !client_jar) {
        set_err(err, err_sz, "classpath inputs missing");
        return false;
    }
    DIR *root = opendir(libs_dir);
    if (!root) {
        set_err(err, err_sz, "libraries directory missing");
        return false;
    }
    closedir(root);

    struct stat st;
    if (stat(client_jar, &st) != 0 || !S_ISREG(st.st_mode)) {
        set_err(err, err_sz, "client.jar missing for this version");
        return false;
    }

    std::vector<std::string> jars;
    scan_jars(libs_dir, 0, jars);
    if (jars.empty()) {
        set_err(err, err_sz, "no library jars installed");
        return false;
    }
    std::sort(jars.begin(), jars.end());
    for (size_t i = 0; i < jars.size(); i++) {
        if (i) out->push_back(':');
        out->append(jars[i]);
    }
    out->push_back(':');
    out->append(client_jar);
    return true;
}

static bool read_small_text(const char *path, std::string *out) {
    out->clear();
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return false; }
    long sz = ftell(f);
    if (sz <= 0 || sz > 4 * 1024 * 1024) { fclose(f); return false; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return false; }
    out->resize((size_t)sz);
    size_t n = fread(&(*out)[0], 1, (size_t)sz, f);
    fclose(f);
    if (n != (size_t)sz) { out->clear(); return false; }
    return true;
}

bool mc_classpath_build_version(const char *libs_dir, const char *version_json_path,
                                const char *client_jar, std::string *out,
                                char *err, size_t err_sz) {
    if (!out) {
        set_err(err, err_sz, "classpath output missing");
        return false;
    }
    out->clear();
    if (!libs_dir || !version_json_path || !client_jar) {
        set_err(err, err_sz, "classpath inputs missing");
        return false;
    }
    DIR *root = opendir(libs_dir);
    if (!root) {
        set_err(err, err_sz, "libraries directory missing");
        return false;
    }
    closedir(root);

    std::string json;
    if (!read_small_text(version_json_path, &json)) {
        set_err(err, err_sz, "version JSON missing");
        return false;
    }

    struct stat st;
    if (stat(client_jar, &st) != 0 || !S_ISREG(st.st_mode)) {
        set_err(err, err_sz, "client.jar missing for this version");
        return false;
    }

    const int max_libs = 512;
    std::vector<McLibrary> libs((size_t)max_libs);
    int nlibs = 0;
    McAssetIndex ai;
    McLogConfig log;
    bool has_log = false;
    if (!version_plan_parse(json.c_str(), libs.data(), max_libs, &nlibs,
                            &ai, &log, &has_log)) {
        set_err(err, err_sz, "version JSON invalid");
        return false;
    }
    if (nlibs <= 0) {
        set_err(err, err_sz, "no library jars listed");
        return false;
    }

    std::vector<std::string> seen;
    seen.reserve((size_t)nlibs);
    for (int i = 0; i < nlibs; i++) {
        // LWJGL 3.3+ version JSONs list per-platform native jars as separate
        // libraries. Never put those jars on the classpath: LWJGL's
        // Library.loadSystem prefers an embedded native resource and would
        // extract the Linux ELF from the jar instead of loading our PS4 PRX
        // from org.lwjgl.librarypath (failing with sceKernelLoadStartModule).
        const char *base = strrchr(libs[i].path, '/');
        base = base ? base + 1 : libs[i].path;
        if (is_native_jar(base)) continue;
        std::string full = std::string(libs_dir) + "/" + libs[i].path;
        bool dup = false;
        for (size_t j = 0; j < seen.size(); j++) {
            if (seen[j] == full) { dup = true; break; }
        }
        if (dup) continue;
        if (stat(full.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) {
            char msg[192];
            snprintf(msg, sizeof(msg), "missing library: %.140s", libs[i].path);
            set_err(err, err_sz, msg);
            return false;
        }
        seen.push_back(full);
        if (!out->empty()) out->push_back(':');
        out->append(full);
    }
    if (out->empty()) {
        set_err(err, err_sz, "no library jars installed");
        return false;
    }
    out->push_back(':');
    out->append(client_jar);
    return true;
}

static void add_pair(std::vector<std::string> &args, const char *key, const char *val) {
    args.push_back(key);
    args.push_back(val ? val : "");
}

bool mc_launch_parse_jvm_args(const char *args, std::vector<std::string> *out,
                              char *err, size_t err_sz) {
    return tessel_jvm_args_parse(args, out, err, err_sz);
}

void mc_launch_spec(const McAccount *acct, const char *version_id,
                    const char *asset_index, const char *classpath,
                    const char *game_dir, const char *assets_dir,
                    const char *natives_dir, const char *tmp_dir,
                    McLaunchSpec *out, bool offline_mode,
                    int ram_mb, const char *profile_jvm_args) {
    if (!acct || !out) return;
    out->main_class = "net.minecraft.client.main.Main";
    out->jvm_opts.clear();
    out->game_args.clear();

    std::vector<std::string> &o = out->jvm_opts;
    o.push_back("-Dos.name=FreeBSD");
    // The Orbis direct-memory pool (~4.6 GiB) backs the Java heap, compressed
    // class space, thread stacks, native allocations and Mesa's GPU arena and
    // GARLIC buffers alike. The Orbis JDK's heap and class-space reservations
    // fall back to full physical direct-memory mappings when plain PROT_NONE
    // reservations are refused, so keep them modest: 768M default heap + 64m
    // class space plus the 128m code cache leaves flexible budget for
    // metaspace and direct headroom for the game. The 1024M default tried in
    // 1.14 exhausted direct memory on fresh consoles (VK out-of-memory at
    // descriptor-pool creation), so 768M is the hardware-validated default.
    int heap_mb = (ram_mb >= PROFILE_RAM_MIN && ram_mb <= PROFILE_RAM_MAX)
                   ? ram_mb : PROFILE_RAM_DEFAULT;
    o.push_back(std::string("-Xmx") + std::to_string(heap_mb) + "M");
    o.push_back("-XX:CompressedClassSpaceSize=64m");
    o.push_back("-XX:ReservedCodeCacheSize=128m");
    // Raise the metadata threshold above the steady-state live metaspace
    // (~150 MiB) so loading doesn't trigger repeated 100-400 ms full GCs.
    o.push_back("-XX:MetaspaceSize=192m");
    // Minecraft creates availableProcessors-1 = 5 background workers; leave
    // more of the 6 PS4 cores for the render and integrated-server threads.
    o.push_back("-Dmax.bg.threads=3");
    // Per-profile extra options go here, before launcher-required classpath and
    // native library path options so they cannot break launch plumbing.
    if (profile_jvm_args && profile_jvm_args[0]) {
        std::vector<std::string> extra;
        if (mc_launch_parse_jvm_args(profile_jvm_args, &extra, NULL, 0))
            for (size_t i = 0; i < extra.size(); i++) o.push_back(extra[i]);
    }
    o.push_back(std::string("-Djava.class.path=") + (classpath ? classpath : ""));
    o.push_back(std::string("-Djava.library.path=") + (natives_dir ? natives_dir : ""));
    o.push_back(std::string("-Djna.boot.library.path=") + (natives_dir ? natives_dir : ""));
    o.push_back(std::string("-Djna.library.path=") + (natives_dir ? natives_dir : ""));
    o.push_back(std::string("-Dorg.lwjgl.librarypath=") + (natives_dir ? natives_dir : ""));
    o.push_back("-Dorg.lwjgl.system.allocator=system");
    o.push_back(std::string("-Djna.tmpdir=") + (tmp_dir ? tmp_dir : "") + "/jna");
    o.push_back(std::string("-Dorg.lwjgl.system.SharedLibraryExtractPath=") +
                (tmp_dir ? tmp_dir : "") + "/lwjgl");
    o.push_back(std::string("-Dio.netty.native.workdir=") + (tmp_dir ? tmp_dir : "") + "/netty");
    o.push_back("-XX:StackShadowPages=32");
    // Keep GC diagnostics small; the verbose os/mapping log periodically dumps
    // 1000+ mappings synchronously and causes a frame hitch on PS4.
    o.push_back("-Xlog:gc*:file=/data/tessel/gc.log::filecount=2,filesize=4m");
    o.push_back("--sun-misc-unsafe-memory-access=allow");
    o.push_back("--enable-native-access=ALL-UNNAMED");
    o.push_back("--add-exports=java.base/jdk.internal.misc=ALL-UNNAMED");
    o.push_back("-Dminecraft.launcher.brand=tessel");
    o.push_back(std::string("-Dminecraft.launcher.version=") + TESSEL_VERSION);

    std::vector<std::string> &g = out->game_args;
    add_pair(g, "--username", acct->name);
    add_pair(g, "--version", version_id ? version_id : "");
    add_pair(g, "--gameDir", game_dir ? game_dir : "");
    add_pair(g, "--assetsDir", assets_dir ? assets_dir : "");
    add_pair(g, "--assetIndex", asset_index ? asset_index : "");
    add_pair(g, "--uuid", acct->id);
    // Main requires --accessToken even offline; "0" is the conventional dummy.
    add_pair(g, "--accessToken",
             acct->access_token[0] ? acct->access_token : "0");
    add_pair(g, "--versionType", offline_mode ? "offline" : "release");
    // Offline mode must not touch the services API: without this, Minecraft
    // blocks the render thread on the discovery-service fetch and black-screens.
    if (offline_mode) g.push_back("--offlineDeveloperMode");
    if (acct->client_id[0]) add_pair(g, "--clientId", acct->client_id);
    if (acct->xuid[0]) add_pair(g, "--xuid", acct->xuid);
    add_pair(g, "--width", "1920");
    add_pair(g, "--height", "1080");
    // 26.2 shipped a datafixer that resets launcher-written
    // preferredGraphicsBackend to "default" when options.txt has no version
    // (and its safe-startup fallback can drop Vulkan after an unclean exit).
    // Its --graphicsBackend launch argument overrides the in-game setting and
    // keeps this experimental profile on Vulkan; 26.1/26.4.x are unchanged.
    if (version_id_is_262(version_id))
        add_pair(g, "--graphicsBackend", "vulkan");
}

bool mc_launch_assets_dir(const char *assets_root, const char *asset_index_id,
                          bool virtual_assets, char *out, size_t out_sz) {
    if (out && out_sz) out[0] = '\0';
    if (!out || out_sz == 0 || !assets_root || !assets_root[0]) return false;
    int n;
    if (virtual_assets) {
        if (!asset_index_id || !mc_id_valid(asset_index_id, 64)) return false;
        n = snprintf(out, out_sz, "%s/virtual/%s", assets_root, asset_index_id);
    } else {
        n = snprintf(out, out_sz, "%s", assets_root);
    }
    if (n <= 0 || (size_t)n >= out_sz) {
        out[0] = '\0';
        return false;
    }
    return true;
}

static bool legacy_placeholder_value(const char *name, const McAccount *acct,
                                     const char *version_id,
                                     const char *asset_index,
                                     const char *game_dir,
                                     const char *assets_dir,
                                     bool offline_mode,
                                     const std::string &session,
                                     const std::string &access_token,
                                     std::string *value) {
    if (strcmp(name, "auth_player_name") == 0) {
        *value = acct->name;
    } else if (strcmp(name, "version_name") == 0) {
        *value = version_id ? version_id : "";
    } else if (strcmp(name, "game_directory") == 0) {
        *value = game_dir ? game_dir : "";
    } else if (strcmp(name, "assets_root") == 0 ||
               strcmp(name, "game_assets") == 0) {
        *value = assets_dir ? assets_dir : "";
    } else if (strcmp(name, "assets_index_name") == 0) {
        *value = asset_index ? asset_index : "";
    } else if (strcmp(name, "auth_uuid") == 0) {
        *value = acct->id;
    } else if (strcmp(name, "auth_access_token") == 0) {
        *value = access_token;
    } else if (strcmp(name, "auth_session") == 0) {
        *value = session;
    } else if (strcmp(name, "user_properties") == 0) {
        *value = "{}";
    } else if (strcmp(name, "user_type") == 0) {
        *value = "legacy";
    } else if (strcmp(name, "version_type") == 0) {
        *value = offline_mode ? "offline" : "release";
    } else {
        return false;
    }
    return true;
}

static bool expand_legacy_token(const char *tok, const McAccount *acct,
                                const char *version_id,
                                const char *asset_index,
                                const char *game_dir, const char *assets_dir,
                                bool offline_mode, const std::string &session,
                                const std::string &access_token,
                                std::string *out, char *err, size_t err_sz) {
    out->clear();
    for (const char *p = tok; *p;) {
        if (p[0] == '$' && p[1] == '{') {
            const char *q = p + 2;
            const char *end = strchr(q, '}');
            if (!end) {
                set_err(err, err_sz, "unterminated launch argument placeholder");
                return false;
            }
            size_t n = (size_t)(end - q);
            if (n == 0 || n >= 64) {
                set_err(err, err_sz, "invalid launch argument placeholder");
                return false;
            }
            char name[64];
            memcpy(name, q, n);
            name[n] = '\0';
            std::string value;
            if (!legacy_placeholder_value(name, acct, version_id, asset_index,
                                          game_dir, assets_dir, offline_mode,
                                          session, access_token, &value)) {
                set_err(err, err_sz, "unsupported launch argument placeholder");
                return false;
            }
            out->append(value);
            p = end + 1;
        } else {
            out->push_back(*p++);
        }
        if (out->size() > 16384) {
            set_err(err, err_sz, "launch argument too long");
            return false;
        }
    }
    return true;
}

bool mc_launch_spec_lwjgl2(const McAccount *acct, const char *version_id,
                           const char *asset_index, const char *classpath,
                           const char *game_dir, const char *assets_dir,
                           const char *natives_dir, const char *tmp_dir,
                           const McLaunchMetadata *meta, McLaunchSpec *out,
                           bool offline_mode, int ram_mb,
                           const char *profile_jvm_args, char *err,
                           size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!acct || !out || !meta || !meta->main_class[0] ||
        !meta->minecraft_arguments[0]) {
        set_err(err, err_sz, "launch metadata missing");
        return false;
    }
    out->main_class = meta->main_class;
    out->jvm_opts.clear();
    out->game_args.clear();

    std::vector<std::string> &o = out->jvm_opts;
    o.push_back("-Dos.name=FreeBSD");
    int heap_mb = (ram_mb >= PROFILE_RAM_MIN && ram_mb <= PROFILE_RAM_MAX)
                   ? ram_mb : PROFILE_RAM_DEFAULT;
    o.push_back(std::string("-Xmx") + std::to_string(heap_mb) + "M");
    o.push_back("-XX:CompressedClassSpaceSize=64m");
    o.push_back("-XX:ReservedCodeCacheSize=128m");
    o.push_back("-XX:MetaspaceSize=192m");
    o.push_back("-Dmax.bg.threads=3");
    if (profile_jvm_args && profile_jvm_args[0]) {
        std::vector<std::string> extra;
        if (mc_launch_parse_jvm_args(profile_jvm_args, &extra, NULL, 0))
            for (size_t i = 0; i < extra.size(); i++) o.push_back(extra[i]);
    }
    const char *nd = natives_dir ? natives_dir : "";
    std::string full_cp = std::string(nd) + "/tessel-lwjgl2-compat.jar";
    if (classpath && classpath[0]) {
        full_cp.push_back(':');
        full_cp.append(classpath);
    }
    o.push_back(std::string("-Djava.class.path=") + full_cp);
    o.push_back(std::string("-Djava.library.path=") + nd);
    o.push_back(std::string("-Djna.boot.library.path=") + nd);
    o.push_back(std::string("-Djna.library.path=") + nd);
    o.push_back(std::string("-Dorg.lwjgl.librarypath=") + nd);
    o.push_back(std::string("-Djna.tmpdir=") + (tmp_dir ? tmp_dir : "") + "/jna");
    o.push_back(std::string("-Dio.netty.native.workdir=") +
                (tmp_dir ? tmp_dir : "") + "/netty");
    o.push_back("-XX:StackShadowPages=32");
    o.push_back("-Xlog:gc*:file=/data/tessel/gc.log::filecount=2,filesize=4m");
    o.push_back("--sun-misc-unsafe-memory-access=allow");
    o.push_back("--enable-native-access=ALL-UNNAMED");
    o.push_back("--add-exports=java.base/jdk.internal.misc=ALL-UNNAMED");
    o.push_back("--add-opens=java.base/java.nio=ALL-UNNAMED");
    o.push_back("-Djava.awt.headless=false");
    o.push_back("-Dorbis.awt.toolkit=org.tessel.compat.TesselToolkit");
    o.push_back("-Dorbis.awt.graphicsenv=org.tessel.compat.TesselGraphicsEnvironment");
    o.push_back("-Dminecraft.launcher.brand=tessel");
    o.push_back(std::string("-Dminecraft.launcher.version=") + TESSEL_VERSION);

    std::string access_token = offline_mode
        ? std::string("0")
        : (acct->access_token[0] ? std::string(acct->access_token)
                                 : std::string("0"));
    std::string session;
    if (offline_mode) {
        session = "0";
    } else if (acct->access_token[0]) {
        session = "token:" + access_token + ":" + acct->id;
    } else {
        session = "0";
    }

    std::vector<std::string> &g = out->game_args;
    const char *p = meta->minecraft_arguments;
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
        if (!*p) break;
        const char *start = p;
        while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r') p++;
        size_t len = (size_t)(p - start);
        if (len > 8192) {
            set_err(err, err_sz, "launch argument template too long");
            return false;
        }
        char tok[8193];
        memcpy(tok, start, len);
        tok[len] = '\0';
        std::string expanded;
        if (!expand_legacy_token(tok, acct, version_id, asset_index, game_dir,
                                 assets_dir, offline_mode, session,
                                 access_token, &expanded, err, err_sz))
            return false;
        g.push_back(expanded);
        if (g.size() > 512) {
            set_err(err, err_sz, "too many launch arguments");
            return false;
        }
    }
    if (g.empty()) {
        set_err(err, err_sz, "empty minecraftArguments");
        return false;
    }
    bool have_width = false, have_height = false;
    for (size_t i = 0; i < g.size(); i++) {
        if (g[i] == "--width" || strncmp(g[i].c_str(), "--width=", 8) == 0)
            have_width = true;
        if (g[i] == "--height" || strncmp(g[i].c_str(), "--height=", 9) == 0)
            have_height = true;
    }
    if (!have_width) add_pair(g, "--width", "1920");
    if (!have_height) add_pair(g, "--height", "1080");
    return true;
}

// Fancy visuals with a console-friendly view/server distance.  "custom" is
// required: with graphicsPreset set to "fancy", Options.load re-applies the
// preset and overwrites renderDistance/simulationDistance back to 16/12.
static const char *const PERF_OPTIONS[][2] = {
    // Prefer Vulkan directly: trying OpenGL first (or the game's crash
    // fallback to "opengl") makes libSDL3 initialize its own embedded RADV
    // copy, which allocates a second 1024 MiB direct-memory arena that stays
    // mapped after the OpenGL backend fails and is rejected.
    {"preferredGraphicsBackend", "\"vulkan\""},
    {"graphicsPreset", "\"custom\""},
    {"renderDistance", "6"},
    {"simulationDistance", "5"},
    {"prioritizeChunkUpdates", "0"},
    {"chunkSectionFadeInTime", "0.0"},
    {"inactivityFpsLimit", "\"minimized\""},
    {"enableVsync", "true"},
    {"maxFps", "60"},
    {"glDebugVerbosity", "0"},
    {"ao", "true"},
    {"biomeBlendRadius", "2"},
    {"cutoutLeaves", "true"},
    {"entityDistanceScaling", "1.0"},
    {"entityShadows", "true"},
    {"improvedFog", "true"},
    {"improvedTransparency", "false"},
    {"mipmapLevels", "4"},
    {"particles", "0"},
    {"renderClouds", "\"true\""},
    {"cloudRange", "64"},
    {"textureFiltering", "1"},
    {"vignette", "false"},
    {"weatherRadius", "10"},
    {"maxAnisotropyBit", "1"},
};

static bool version_id_is_262(const char *version_id) {
    if (!version_id || strncmp(version_id, "26.2", 4) != 0) return false;
    char c = version_id[4];
    return c == '\0' || c == '-' || c == '.';
}

static bool plan_prefers_opengl(McNativePlan plan, const char *version_id) {
    switch (plan) {
        case MC_NATIVE_LWJGL2:
            return true;
        case MC_NATIVE_GLFW_316:
        case MC_NATIVE_GLFW_321:
        case MC_NATIVE_GLFW_331:
        case MC_NATIVE_GLFW_332:
        case MC_NATIVE_GLFW_333:
            return true;
        case MC_NATIVE_GLFW_341:
            // 26.2 is the Vulkan GLFWVulkan client; 26.1 (and the default
            // when no version id is supplied) stays on the OpenGL path.
            return !version_id_is_262(version_id);
        default:
            return false;
    }
}

static const char *perf_option_value(int i, McNativePlan plan,
                                     const char *version_id) {
    if (strcmp(PERF_OPTIONS[i][0], "preferredGraphicsBackend") == 0)
        return plan_prefers_opengl(plan, version_id) ? "\"opengl\""
                                                    : "\"vulkan\"";
    return PERF_OPTIONS[i][1];
}

bool mc_options_apply_perf(const char *path, char *err, size_t err_sz,
                           McNativePlan plan, const char *version_id) {
    if (!path || !path[0]) {
        set_err(err, err_sz, "options path missing");
        return false;
    }
    FILE *f = fopen(path, "rb");
    if (!f && errno != ENOENT) {
        set_err(err, err_sz, "options.txt unreadable");
        return false;
    }
    const size_t kMaxOptions = 4 * 1024 * 1024;
    try {
        std::string data;
        bool read_ok = true;
        if (f) {
            if (fseek(f, 0, SEEK_END) == 0) {
                long fsz = ftell(f);
                if (fsz < 0 || (size_t)fsz > kMaxOptions) {
                    fclose(f);
                    f = NULL;
                    set_err(err, err_sz, "options.txt unreadable or too large");
                    return false;
                }
                if (fseek(f, 0, SEEK_SET) != 0) {
                    fclose(f);
                    f = NULL;
                    set_err(err, err_sz, "options.txt unreadable");
                    return false;
                }
                if (fsz > 0) {
                    data.resize((size_t)fsz);
                    size_t got = fread(&data[0], 1, (size_t)fsz, f);
                    read_ok = (got == (size_t)fsz) && !ferror(f);
                }
            } else {
                // Non-seekable input: stream with a hard cap before buffering.
                char chunk[4096];
                size_t n;
                while ((n = fread(chunk, 1, sizeof(chunk), f)) > 0) {
                    if (data.size() + n > kMaxOptions) {
                        fclose(f);
                        f = NULL;
                        set_err(err, err_sz, "options.txt unreadable or too large");
                        return false;
                    }
                    data.append(chunk, n);
                }
                read_ok = !ferror(f);
            }
            fclose(f);
            f = NULL;
            if (!read_ok) {
                set_err(err, err_sz, "options.txt unreadable");
                return false;
            }
        }
        // If options.txt does not exist yet (new profile/version), fall
        // through with empty `data` and write our console-friendly defaults
        // now. Letting the game create it first uses defaults such as 12-16
        // chunk view distance, fancy graphics and 120 FPS cap, which makes
        // first launch/world generation very slow on PS4 (notably 1.18.2).

        const int nopts = (int)(sizeof(PERF_OPTIONS) / sizeof(PERF_OPTIONS[0]));
        std::vector<bool> seen((size_t)nopts, false);
        std::string out;
        out.reserve(data.size() + 512);
        size_t pos = 0;
        while (pos < data.size()) {
            size_t nl = data.find('\n', pos);
            bool had_nl = nl != std::string::npos;
            size_t end = had_nl ? nl : data.size();
            std::string line = data.substr(pos, end - pos);
            pos = had_nl ? nl + 1 : data.size();
            size_t colon = line.find(':');
            if (colon != std::string::npos && colon > 0) {
                std::string key = line.substr(0, colon);
                for (int i = 0; i < nopts; i++) {
                    if (key == PERF_OPTIONS[i][0]) {
                        line = key;
                        line.push_back(':');
                        line += perf_option_value(i, plan, version_id);
                        seen[(size_t)i] = true;
                        break;
                    }
                }
            }
            out += line;
            if (had_nl || pos <= data.size()) out.push_back('\n');
        }
        for (int i = 0; i < nopts; i++) {
            if (!seen[(size_t)i]) {
                out += PERF_OPTIONS[i][0];
                out.push_back(':');
                out += perf_option_value(i, plan, version_id);
                out.push_back('\n');
            }
        }

        char tmp[560];
        int tfd = tessel_open_atomic_temp(path, tmp, sizeof(tmp), 0644);
        if (tfd < 0) {
            set_err(err, err_sz, "options temp file unwritable");
            return false;
        }
        FILE *wf = fdopen(tfd, "wb");
        if (!wf) {
            close(tfd);
            unlink(tmp);
            set_err(err, err_sz, "options temp file unwritable");
            return false;
        }
        bool write_ok = fwrite(out.data(), 1, out.size(), wf) == out.size() && fflush(wf) == 0;
        if (fclose(wf) != 0) write_ok = false;
        if (!write_ok || rename(tmp, path) != 0) {
            unlink(tmp);
            set_err(err, err_sz, "options.txt write failed");
            return false;
        }
        return true;
    } catch (const std::bad_alloc &) {
        if (f) fclose(f);
        set_err(err, err_sz, "options.txt out of memory");
        return false;
    } catch (...) {
        if (f) fclose(f);
        set_err(err, err_sz, "options.txt out of memory");
        return false;
    }
}
