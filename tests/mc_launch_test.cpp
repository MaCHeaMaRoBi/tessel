#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include "mc_launch.h"
#include "profiles.h"
#include "fs_util.h"

static const char *BASE = "/tmp/tessel_launch_test";

static void mkdir_p(const char *p) {
    char buf[256];
    snprintf(buf, sizeof(buf), "%s", p);
    for (char *q = buf + 1; *q; q++) {
        if (*q == '/') {
            *q = '\0';
            mkdir(buf, 0755);
            *q = '/';
        }
    }
    mkdir(buf, 0755);
}

static void write_file(const char *path, const char *data) {
    FILE *f = fopen(path, "wb");
    assert(f);
    fwrite(data, 1, strlen(data), f);
    fclose(f);
}

static bool has_opt(const std::vector<std::string> &v, const char *want) {
    for (size_t i = 0; i < v.size(); i++)
        if (v[i] == want) return true;
    return false;
}

static const char *arg_val(const std::vector<std::string> &v, const char *key) {
    for (size_t i = 0; i + 1 < v.size(); i++)
        if (v[i] == key) return v[i + 1].c_str();
    return NULL;
}

static std::string read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    assert(f);
    std::string out;
    char buf[1024];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
    fclose(f);
    return out;
}

int main(void) {
    McAccount a;
    const char *json =
        "{\"name\":\"Steve\",\"id\":\"11111111-2222-3333-4444-555555555555\","
        "\"mc_access_token\":\"TOKEN123\",\"refresh_token\":\"R\","
        "\"xuid\":\"12345\",\"clientId\":\"cid\"}";
    assert(mc_account_parse(json, &a));
    assert(strcmp(a.name, "Steve") == 0);
    assert(strcmp(a.id, "11111111-2222-3333-4444-555555555555") == 0);
    assert(strcmp(a.access_token, "TOKEN123") == 0);
    assert(strcmp(a.xuid, "12345") == 0);
    assert(strcmp(a.client_id, "cid") == 0);

    // Optional xuid/clientId may be absent.
    assert(mc_account_parse(
        "{\"name\":\"Alex\",\"id\":\"id\",\"mc_access_token\":\"T\"}", &a));
    assert(a.xuid[0] == '\0' && a.client_id[0] == '\0');

    // Required fields, bad types and control characters are rejected.
    assert(!mc_account_parse("{\"name\":\"Steve\",\"id\":\"id\"}", &a));
    assert(!mc_account_parse("{\"name\":\"\",\"id\":\"id\",\"mc_access_token\":\"T\"}", &a));
    assert(!mc_account_parse("{\"name\":\"S\",\"id\":7,\"mc_access_token\":\"T\"}", &a));
    assert(!mc_account_parse("{\"name\":\"a\\u0001b\",\"id\":\"id\",\"mc_access_token\":\"T\"}", &a));
    assert(!mc_account_parse("not json", &a));
    assert(!mc_account_parse(NULL, &a));
    assert(!mc_account_parse("[]", &a));
    assert(!mc_account_parse("", &a));
    assert(!mc_account_parse(
        "{\"name\":\"S\",\"id\":\"i\",\"mc_access_token\":\"T\",\"xuid\":7}", &a));
    assert(!mc_account_parse(
        "{\"name\":\"S\",\"id\":\"i\",\"mc_access_token\":\"T\",\"clientId\":[]}", &a));
    assert(!mc_account_parse(
        "{\"name\":\"S\",\"id\":\"i\",\"mc_access_token\":\"T\",\"xuid\":\"a\\u0001b\"}", &a));
    assert(!mc_account_parse(
        "{\"name\":\"S\",\"id\":\"i\",\"mc_access_token\":\"T\",\"xuid\":\"a\\u007fb\"}", &a));

    // Field boundary lengths and output clearing on failure.
    auto account_json = [](const std::string &name, const std::string &id,
                           const std::string &tok, const std::string &xuid,
                           const std::string &cid) {
        return std::string("{\"name\":\"") + name + "\",\"id\":\"" + id +
               "\",\"mc_access_token\":\"" + tok + "\",\"xuid\":\"" + xuid +
               "\",\"clientId\":\"" + cid + "\"}";
    };
    std::string n63(63, 'n'), n64(64, 'n');
    assert(mc_account_parse(account_json(n63, "id", "tok", "x", "c").c_str(), &a));
    assert(strlen(a.name) == 63);
    assert(!mc_account_parse(account_json(n64, "id", "tok", "x", "c").c_str(), &a));
    assert(a.name[0] == '\0' && a.access_token[0] == '\0');
    assert(mc_account_parse(account_json("S", n63, "tok", "x", "c").c_str(), &a));
    assert(strlen(a.id) == 63);
    assert(!mc_account_parse(account_json("S", n64, "tok", "x", "c").c_str(), &a));
    std::string t8191(8191, 't'), t8192(8192, 't');
    assert(mc_account_parse(account_json("S", "id", t8191, "x", "c").c_str(), &a));
    assert(strlen(a.access_token) == 8191);
    assert(!mc_account_parse(account_json("S", "id", t8192, "x", "c").c_str(), &a));
    assert(a.access_token[0] == '\0');
    std::string u63(63, 'u'), u64(64, 'u');
    assert(mc_account_parse(account_json("S", "id", "tok", u63, "c").c_str(), &a));
    assert(strlen(a.xuid) == 63);
    assert(!mc_account_parse(account_json("S", "id", "tok", u64, "c").c_str(), &a));
    std::string c127(127, 'c'), c128(128, 'c');
    assert(mc_account_parse(account_json("S", "id", "tok", "x", c127).c_str(), &a));
    assert(strlen(a.client_id) == 127);
    assert(!mc_account_parse(account_json("S", "id", "tok", "x", c128).c_str(), &a));

    // Load/clear round-trip from disk.
    mkdir_p(BASE);
    std::string accpath = std::string(BASE) + "/account.json";
    write_file(accpath.c_str(),
        "{\"name\":\"Steve\",\"id\":\"id-1\",\"mc_access_token\":\"TOK\"}");
    char err[160] = "";
    assert(mc_account_load(accpath.c_str(), &a, err, sizeof(err)));
    assert(strcmp(a.name, "Steve") == 0 && strcmp(a.access_token, "TOK") == 0);
    mc_account_clear(&a);
    assert(a.name[0] == '\0' && a.id[0] == '\0' && a.access_token[0] == '\0');

    assert(!mc_account_load("/tmp/tessel_launch_test/does-not-exist-account.json", &a, err, sizeof(err)));
    assert(strstr(err, "no saved account") != NULL);
    std::string badpath = std::string(BASE) + "/bad.json";
    write_file(badpath.c_str(), "{\"name\":\"Steve\"}");
    assert(!mc_account_load(badpath.c_str(), &a, err, sizeof(err)));
    assert(strstr(err, "account.json invalid") != NULL);
    assert(a.access_token[0] == '\0');
    write_file(badpath.c_str(), "");
    assert(!mc_account_load(badpath.c_str(), &a, err, sizeof(err)));
    assert(strstr(err, "unreadable") != NULL);
    FILE *bigacc = fopen(badpath.c_str(), "wb");
    assert(bigacc);
    assert(fseek(bigacc, 1024 * 1024 + 1, SEEK_SET) == 0);
    fputc(' ', bigacc);
    fclose(bigacc);
    assert(!mc_account_load(badpath.c_str(), &a, err, sizeof(err)));
    assert(strstr(err, "unreadable") != NULL);

    // Preflight classification: user-fixable launch failures are guided in
    // the launcher instead of opening a crash report; real runtime failures
    // remain on the normal crash/launch-failure path.
    assert(mc_preflight_action_for_error(NULL) == MC_PREFLIGHT_NONE);
    assert(mc_preflight_action_for_error("") == MC_PREFLIGHT_NONE);
    assert(mc_preflight_action_for_error("no saved account; sign in first") ==
           MC_PREFLIGHT_ACCOUNT);
    assert(mc_preflight_action_for_error("account.json invalid; sign in again") ==
           MC_PREFLIGHT_ACCOUNT);
    assert(mc_preflight_action_for_error("account.json unreadable") ==
           MC_PREFLIGHT_ACCOUNT);
    assert(mc_preflight_action_for_error("offline profile not loaded") ==
           MC_PREFLIGHT_OFFLINE_ACCOUNT);
    assert(mc_preflight_action_for_error("no launch profile selected") ==
           MC_PREFLIGHT_PROFILE);
    assert(mc_preflight_action_for_error("profile game folder invalid") ==
           MC_PREFLIGHT_PROFILE);
    assert(mc_preflight_action_for_error("could not create profile mods folder: denied") ==
           MC_PREFLIGHT_PROFILE);
    assert(mc_preflight_action_for_error("Fabric library missing; reinstall Fabric") ==
           MC_PREFLIGHT_FABRIC);
    assert(mc_preflight_action_for_error("Fabric profile JSON invalid") ==
           MC_PREFLIGHT_FABRIC);
    assert(mc_preflight_action_for_error("client.jar missing for this version") ==
           MC_PREFLIGHT_INSTALL);
    assert(mc_preflight_action_for_error("missing library: foo/bar.jar") ==
           MC_PREFLIGHT_INSTALL);
    assert(mc_preflight_action_for_error("Minecraft 26.4.1 native files are missing - reinstall package") ==
           MC_PREFLIGHT_INSTALL);
    assert(mc_preflight_action_for_error("version asset index missing; reinstall version") ==
           MC_PREFLIGHT_INSTALL);
    assert(mc_preflight_action_for_error("JNI_CreateJavaVM failed 1") ==
           MC_PREFLIGHT_NONE);
    assert(mc_preflight_action_for_error("Minecraft exited with an error") ==
           MC_PREFLIGHT_NONE);
    assert(strstr(mc_preflight_status_message(MC_PREFLIGHT_ACCOUNT),
                  "Play offline") != NULL);
    for (int pa = MC_PREFLIGHT_ACCOUNT; pa <= MC_PREFLIGHT_INSTALL; pa++) {
        const char *msg = mc_preflight_status_message((McPreflightAction)pa);
        assert(msg && msg[0]);
        assert(strstr(msg, "crash") == NULL);
        assert(strstr(msg, "Crash") == NULL);
    }
    assert(mc_preflight_status_message(MC_PREFLIGHT_NONE)[0] == '\0');

    // Classpath scan: includes nested jars, drops *-natives-*.jar and non-jars,
    // and puts client.jar first so Main lookup finds it immediately.
    std::string libs = std::string(BASE) + "/libs";
    std::string empty_libs = std::string(BASE) + "/empty_libs";
    mkdir_p(libs.c_str());
    mkdir_p((libs + "/sub").c_str());
    mkdir_p(empty_libs.c_str());
    write_file((libs + "/a.jar").c_str(), "x");
    write_file((libs + "/sub/b.jar").c_str(), "x");
    write_file((libs + "/bad-1.2-natives-linux.jar").c_str(), "x");
    write_file((libs + "/sub/bad-2-natives-linux.jar").c_str(), "x");
    write_file((libs + "/readme.txt").c_str(), "x");
    std::string client = std::string(BASE) + "/client.jar";
    write_file(client.c_str(), "x");

    std::string cp;
    assert(mc_classpath_build(libs.c_str(), client.c_str(), &cp, err, sizeof(err)));
    std::string expect = client + ":" + libs + "/a.jar:" + libs + "/sub/b.jar";
    assert(cp == expect);

    assert(!mc_classpath_build("/tmp/tessel_launch_test/no-such-libs", client.c_str(), &cp, err, sizeof(err)));
    assert(strstr(err, "libraries directory missing") != NULL);
    assert(!mc_classpath_build(libs.c_str(), "/tmp/tessel_launch_test/no-client.jar", &cp, err, sizeof(err)));
    assert(strstr(err, "client.jar missing") != NULL);
    assert(!mc_classpath_build(empty_libs.c_str(), client.c_str(), &cp, err, sizeof(err)));
    assert(strstr(err, "no library jars") != NULL);

    // Version-aware classpath: client.jar first, then only libraries listed
    // for this version in JSON order, ignoring other versions' jars.
    {
        const char *sha = "a9993e364706816aba3e25717850c26c9cd0d89d";
        std::string vdir = std::string(BASE) + "/version_plan";
        std::string vlibs = vdir + "/libs";
        mkdir_p((vlibs + "/a").c_str());
        mkdir_p((vlibs + "/sub").c_str());
        mkdir_p((vlibs + "/other").c_str());
        write_file((vlibs + "/a/a.jar").c_str(), "x");
        write_file((vlibs + "/sub/b.jar").c_str(), "x");
        write_file((vlibs + "/other/old.jar").c_str(), "x");
        mkdir_p((vlibs + "/a").c_str());
        write_file((vlibs + "/a/a-3.3.1-natives-linux.jar").c_str(), "x");
        std::string vclient = vdir + "/client.jar";
        write_file(vclient.c_str(), "x");
        FILE *jf = fopen((vdir + "/version.json").c_str(), "wb");
        assert(jf);
        fprintf(jf,
            "{\"assetIndex\":{\"id\":\"36\",\"url\":\"https://x/36.json\",\"sha1\":\"%s\",\"size\":1},"
            "\"libraries\":["
            "{\"downloads\":{\"artifact\":{\"path\":\"sub/b.jar\",\"url\":\"https://x/b\",\"sha1\":\"%s\",\"size\":1}}},"
            "{\"rules\":[{\"action\":\"allow\",\"os\":{\"name\":\"windows\"}}],\"downloads\":{\"artifact\":{\"path\":\"a/a.jar\",\"url\":\"https://x/a\",\"sha1\":\"%s\",\"size\":1}}},"
            "{\"downloads\":{\"artifact\":{\"path\":\"a/a-3.3.1-natives-linux.jar\",\"url\":\"https://x/n\",\"sha1\":\"%s\",\"size\":1}}},"
            "{\"downloads\":{\"artifact\":{\"path\":\"a/a.jar\",\"url\":\"https://x/a\",\"sha1\":\"%s\",\"size\":1}}}"
            "]}", sha, sha, sha, sha, sha);
        fclose(jf);
        assert(mc_classpath_build_version(vlibs.c_str(), (vdir + "/version.json").c_str(),
                                          vclient.c_str(), &cp, err, sizeof(err)));
        std::string vexpect = vclient + ":" + vlibs + "/sub/b.jar:" + vlibs + "/a/a.jar";
        assert(cp == vexpect);
        assert(cp.find("old.jar") == std::string::npos);
        assert(cp.find("-natives-") == std::string::npos);

        assert(!mc_classpath_build_version(vlibs.c_str(), (vdir + "/missing.json").c_str(),
                                           vclient.c_str(), &cp, err, sizeof(err)));
        assert(strstr(err, "version JSON missing") != NULL);
        assert(!mc_classpath_build_version("/tmp/tessel_launch_test/no-such-libs",
                                           (vdir + "/version.json").c_str(),
                                           vclient.c_str(), &cp, err, sizeof(err)));
        assert(strstr(err, "libraries directory missing") != NULL);
        assert(!mc_classpath_build_version(vlibs.c_str(), (vdir + "/version.json").c_str(),
                                           "/tmp/tessel_launch_test/no-client.jar", &cp, err, sizeof(err)));
        assert(strstr(err, "client.jar missing") != NULL);

        std::string miss_json = vdir + "/missing_lib.json";
        FILE *mf = fopen(miss_json.c_str(), "wb");
        assert(mf);
        fprintf(mf,
            "{\"assetIndex\":{\"id\":\"36\",\"url\":\"https://x/36.json\",\"sha1\":\"%s\",\"size\":1},"
            "\"libraries\":[{\"downloads\":{\"artifact\":{\"path\":\"nope/missing.jar\",\"url\":\"https://x/m\",\"sha1\":\"%s\",\"size\":1}}}]}",
            sha, sha);
        fclose(mf);
        assert(!mc_classpath_build_version(vlibs.c_str(), miss_json.c_str(),
                                           vclient.c_str(), &cp, err, sizeof(err)));
        assert(strstr(err, "missing library") != NULL);
        assert(strstr(err, "nope/missing.jar") != NULL);
    }

    // Launch spec: JVM options and game arguments.
    McAccount acct;
    memset(&acct, 0, sizeof(acct));
    snprintf(acct.name, sizeof(acct.name), "Steve");
    snprintf(acct.id, sizeof(acct.id), "uuid-1");
    snprintf(acct.access_token, sizeof(acct.access_token), "AT-1");
    McLaunchSpec spec;
    spec.main_class = "stale.Main";
    mc_launch_spec(&acct, "26.4", "36", "/lib/a.jar:/client.jar",
                   "/game", "/assets", "/natives", "/tmp", &spec, false);
    assert(spec.main_class == "net.minecraft.client.main.Main");
    assert(has_opt(spec.jvm_opts, "-Dos.name=FreeBSD"));
    assert(has_opt(spec.jvm_opts, "-Xmx768M"));
    assert(has_opt(spec.jvm_opts, "-XX:CompressedClassSpaceSize=64m"));
    assert(has_opt(spec.jvm_opts, "-XX:ReservedCodeCacheSize=384m"));
    assert(has_opt(spec.jvm_opts, "-XX:Tier4InvocationThreshold=10000"));
    assert(has_opt(spec.jvm_opts, "-XX:Tier4BackEdgeThreshold=80000"));
    assert(has_opt(spec.jvm_opts, "-XX:Tier4CompileThreshold=30000"));
    assert(has_opt(spec.jvm_opts, "-XX:Tier4MinInvocationThreshold=1200"));
    assert(has_opt(spec.jvm_opts, "-XX:MetaspaceSize=192m"));
    assert(has_opt(spec.jvm_opts, "-Dmax.bg.threads=3"));
    assert(has_opt(spec.jvm_opts, "-Djava.class.path=/lib/a.jar:/client.jar"));
    assert(has_opt(spec.jvm_opts, "-Djava.library.path=/natives"));
    assert(has_opt(spec.jvm_opts, "-Djna.boot.library.path=/natives"));
    assert(has_opt(spec.jvm_opts, "-Djna.library.path=/natives"));
    assert(has_opt(spec.jvm_opts, "-Dorg.lwjgl.librarypath=/natives"));
    assert(has_opt(spec.jvm_opts, "-Dorg.lwjgl.system.allocator=system"));
    assert(has_opt(spec.jvm_opts, "-Djna.tmpdir=/tmp/jna"));
    assert(has_opt(spec.jvm_opts, "-Dorg.lwjgl.system.SharedLibraryExtractPath=/tmp/lwjgl"));
    assert(has_opt(spec.jvm_opts, "-Dio.netty.native.workdir=/tmp/netty"));
    assert(has_opt(spec.jvm_opts, "-XX:StackShadowPages=32"));
    for (auto &o : spec.jvm_opts)
        assert(o.find("Xlog:os=info") == std::string::npos);
    assert(has_opt(spec.jvm_opts,
                   "-Xlog:gc*:file=/data/tessel/gc.log::filecount=2,filesize=4m"));
    assert(has_opt(spec.jvm_opts,
                   "--sun-misc-unsafe-memory-access=allow"));
    assert(has_opt(spec.jvm_opts, "--enable-native-access=ALL-UNNAMED"));
    assert(has_opt(spec.jvm_opts, "--add-exports=java.base/jdk.internal.misc=ALL-UNNAMED"));
    assert(has_opt(spec.jvm_opts, "-Dminecraft.launcher.brand=tessel"));
    assert(has_opt(spec.jvm_opts, "-Dminecraft.launcher.version=1.29"));

    assert(spec.game_args.size() % 2 == 0);
    assert(strcmp(arg_val(spec.game_args, "--username"), "Steve") == 0);
    assert(strcmp(arg_val(spec.game_args, "--version"), "26.4") == 0);
    assert(strcmp(arg_val(spec.game_args, "--gameDir"), "/game") == 0);
    assert(strcmp(arg_val(spec.game_args, "--assetsDir"), "/assets") == 0);
    assert(strcmp(arg_val(spec.game_args, "--assetIndex"), "36") == 0);
    assert(strcmp(arg_val(spec.game_args, "--uuid"), "uuid-1") == 0);
    assert(strcmp(arg_val(spec.game_args, "--accessToken"), "AT-1") == 0);
    assert(strcmp(arg_val(spec.game_args, "--versionType"), "release") == 0);
    assert(strcmp(arg_val(spec.game_args, "--width"), "1920") == 0);
    assert(strcmp(arg_val(spec.game_args, "--height"), "1080") == 0);
    assert(arg_val(spec.game_args, "--clientId") == NULL);
    assert(arg_val(spec.game_args, "--xuid") == NULL);
    assert(arg_val(spec.game_args, "--graphicsBackend") == NULL);

    // Per-profile resolution: replaces existing --width/--height pairs
    // (including --width= forms) and inserts them when absent.
    {
        McLaunchSpec rspec = spec;
        assert(mc_launch_apply_resolution(&rspec, 1280, 720));
        assert(strcmp(arg_val(rspec.game_args, "--width"), "1280") == 0);
        assert(strcmp(arg_val(rspec.game_args, "--height"), "720") == 0);
        int wc = 0, hc = 0;
        for (size_t i = 0; i < rspec.game_args.size(); i++) {
            if (rspec.game_args[i] == "--width") wc++;
            if (rspec.game_args[i] == "--height") hc++;
        }
        assert(wc == 1 && hc == 1);
        assert(rspec.game_args.size() % 2 == 0);

        McLaunchSpec eqspec;
        eqspec.game_args = {"--username", "Steve", "--width=1920",
                            "--height=1080", "--versionType", "release"};
        assert(mc_launch_apply_resolution(&eqspec, 1280, 720));
        assert(eqspec.game_args.size() == 6);
        assert(eqspec.game_args[2] == "--width=1280");
        assert(eqspec.game_args[3] == "--height=720");

        McLaunchSpec addspec;
        addspec.game_args = {"--username", "Steve"};
        assert(mc_launch_apply_resolution(&addspec, 1280, 720));
        assert(strcmp(arg_val(addspec.game_args, "--username"), "Steve") == 0);
        assert(strcmp(arg_val(addspec.game_args, "--width"), "1280") == 0);
        assert(strcmp(arg_val(addspec.game_args, "--height"), "720") == 0);

        McLaunchSpec badspec;
        badspec.game_args = {"--width", "1920", "--height", "1080"};
        assert(!mc_launch_apply_resolution(&badspec, 0, 720));
        assert(!mc_launch_apply_resolution(&badspec, 1280, -1));
        assert(!mc_launch_apply_resolution(NULL, 1280, 720));
        assert(badspec.game_args[1] == "1920");
    }

    // 26.2 needs the explicit Vulkan launch argument because the game's
    // options datafixer/safe-startup fallback can reset preferredGraphicsBackend.
    {
        McLaunchSpec v262;
        mc_launch_spec(&acct, "26.2", "32", "/cp", "/game", "/assets",
                       "/natives", "/tmp", &v262, false);
        assert(strcmp(arg_val(v262.game_args, "--graphicsBackend"), "vulkan") == 0);
        assert(v262.game_args.size() % 2 == 0);
        McLaunchSpec v261;
        mc_launch_spec(&acct, "26.1", "30", "/cp", "/game", "/assets",
                       "/natives", "/tmp", &v261, false);
        assert(arg_val(v261.game_args, "--graphicsBackend") == NULL);
        McLaunchSpec v262s;
        mc_launch_spec(&acct, "26.2-snapshot-1", "32", "/cp", "/game", "/assets",
                       "/natives", "/tmp", &v262s, false);
        assert(strcmp(arg_val(v262s.game_args, "--graphicsBackend"), "vulkan") == 0);
        static const char *const SNAP263[] = {
            "26.3-snapshot-1", "26.3-snapshot-2", "26.3-snapshot-3",
        };
        for (size_t i = 0; i < sizeof(SNAP263) / sizeof(SNAP263[0]); i++) {
            McLaunchSpec vs;
            mc_launch_spec(&acct, SNAP263[i], "33", "/cp", "/game", "/assets",
                           "/natives", "/tmp", &vs, false);
            assert(strcmp(arg_val(vs.game_args, "--graphicsBackend"), "vulkan") == 0);
        }
        // The 26.3 Modern SDL family has the same crash-reset loop and must
        // receive the explicit Vulkan launch argument too.
        McLaunchSpec v263rel;
        mc_launch_spec(&acct, "26.3", "34", "/cp", "/game", "/assets",
                       "/natives", "/tmp", &v263rel, false);
        assert(strcmp(arg_val(v263rel.game_args, "--graphicsBackend"), "vulkan") == 0);
        static const char *const MODERN263[] = {
            "26.3-snapshot-4", "26.3-snapshot-10", "26.3-pre-1",
            "26.3-rc-1", "26.3.1",
        };
        for (size_t i = 0; i < sizeof(MODERN263) / sizeof(MODERN263[0]); i++) {
            McLaunchSpec vm;
            mc_launch_spec(&acct, MODERN263[i], "34", "/cp", "/game", "/assets",
                           "/natives", "/tmp", &vm, false);
            assert(strcmp(arg_val(vm.game_args, "--graphicsBackend"), "vulkan") == 0);
            assert(vm.game_args.size() % 2 == 0);
        }
        // Fresh 26.3 profile and launch after an unclean startup both keep the
        // explicit Vulkan launch argument while options are normalized.
        std::string opt263 = std::string(BASE) + "/options_263_launch.txt";
        unlink(opt263.c_str());
        char oerr263[128] = "";
        assert(mc_options_apply_perf(opt263.c_str(), oerr263, sizeof(oerr263),
                                     MC_NATIVE_MODERN_SDL, "26.3"));
        std::string fresh263 = read_file(opt263.c_str());
        assert(fresh263.find("preferredGraphicsBackend:\"vulkan\"\n") !=
               std::string::npos);
        assert(strcmp(arg_val(v263rel.game_args, "--graphicsBackend"), "vulkan") == 0);
        write_file(opt263.c_str(),
                   "preferredGraphicsBackend:\"default\"\n"
                   "startedCleanly:false\n"
                   "renderDistance:16\n");
        assert(mc_options_apply_perf(opt263.c_str(), oerr263, sizeof(oerr263),
                                     MC_NATIVE_MODERN_SDL, "26.3"));
        std::string crash263 = read_file(opt263.c_str());
        assert(crash263.find("preferredGraphicsBackend:\"vulkan\"\n") !=
               std::string::npos);
        assert(crash263.find("startedCleanly:false\n") != std::string::npos);
        assert(strcmp(arg_val(v263rel.game_args, "--graphicsBackend"), "vulkan") == 0);
        unlink(opt263.c_str());
        McLaunchSpec v264_default;
        mc_launch_spec(&acct, "26.4", "36", "/cp", "/game", "/assets",
                       "/natives", "/tmp", &v264_default, false);
        assert(arg_val(v264_default.game_args, "--graphicsBackend") == NULL);

        // Stage B: 26.4.1 default stays byte-identical (no backend flag).
        // Only the opt-in OpenGL backend adds --graphicsBackend opengl.
        McLaunchSpec v2641_default;
        mc_launch_spec(&acct, "26.4.1", "36", "/cp", "/game", "/assets",
                       "/natives", "/tmp", &v2641_default, false);
        assert(arg_val(v2641_default.game_args, "--graphicsBackend") == NULL);
        McLaunchSpec v2641_zero;
        mc_launch_spec(&acct, "26.4.1", "36", "/cp", "/game", "/assets",
                       "/natives", "/tmp", &v2641_zero, false, 0, NULL, 0);
        assert(v2641_zero.game_args == v2641_default.game_args);
        assert(v2641_zero.jvm_opts == v2641_default.jvm_opts);
        McLaunchSpec v2641_gl;
        mc_launch_spec(&acct, "26.4.1", "36", "/cp", "/game", "/assets",
                       "/natives", "/tmp", &v2641_gl, false, 0, NULL, 1);
        assert(strcmp(arg_val(v2641_gl.game_args, "--graphicsBackend"),
                      "opengl") == 0);
        assert(v2641_gl.game_args.size() % 2 == 0);
        // Non-viable versions ignore the opt-in flag and keep their defaults.
        McLaunchSpec v264_gl;
        mc_launch_spec(&acct, "26.4", "36", "/cp", "/game", "/assets",
                       "/natives", "/tmp", &v264_gl, false, 0, NULL, 1);
        assert(arg_val(v264_gl.game_args, "--graphicsBackend") == NULL);
        McLaunchSpec v261_gl;
        mc_launch_spec(&acct, "26.1", "30", "/cp", "/game", "/assets",
                       "/natives", "/tmp", &v261_gl, false, 0, NULL, 1);
        assert(arg_val(v261_gl.game_args, "--graphicsBackend") == NULL);
        McLaunchSpec v262_gl;
        mc_launch_spec(&acct, "26.2", "32", "/cp", "/game", "/assets",
                       "/natives", "/tmp", &v262_gl, false, 0, NULL, 1);
        assert(strcmp(arg_val(v262_gl.game_args, "--graphicsBackend"),
                      "vulkan") == 0);
    }

    // Offline mode: no JVM-level flag (JNI_CreateJavaVM rejects unknown
    // options), only game args change.
    McAccount offline_acct;
    memset(&offline_acct, 0, sizeof(offline_acct));
    snprintf(offline_acct.name, sizeof(offline_acct.name), "Offline");
    snprintf(offline_acct.id, sizeof(offline_acct.id), "uuid-off");
    McLaunchSpec offline_spec;
    mc_launch_spec(&offline_acct, "26.4", "36", "/cp", "/game", "/assets",
                   "/natives", "/tmp", &offline_spec, true);
    assert(!has_opt(offline_spec.jvm_opts, "--userType=offline"));
    assert(strcmp(arg_val(offline_spec.game_args, "--versionType"), "offline") == 0);
    // Main always requires --accessToken; offline gets the dummy "0".
    assert(strcmp(arg_val(offline_spec.game_args, "--accessToken"), "0") == 0);
    assert(strcmp(arg_val(offline_spec.game_args, "--width"), "1920") == 0);
    assert(strcmp(arg_val(offline_spec.game_args, "--height"), "1080") == 0);
    // Offline skips the services API fetch that otherwise hangs startup.
    {
        bool has_offline_flag = false;
        for (auto &a : offline_spec.game_args)
            if (a == "--offlineDeveloperMode") has_offline_flag = true;
        assert(has_offline_flag);
        for (auto &a : spec.game_args)
            assert(a != "--offlineDeveloperMode");
    }

    // Online skins (needs internet): off/default stays byte-identical to 1.27;
    // enabling omits ONLY --offlineDeveloperMode, and only on checked versions.
    {
        static const char *const checked[] = {"1.21.11", "26.4.1"};
        static const char *const unchecked[] = {
            "26.4", "26.3", "1.21.1", "1.21.10", "1.20.1", "26.4.2"
        };
        for (size_t i = 0; i < sizeof(checked) / sizeof(checked[0]); i++) {
            McLaunchSpec off, on;
            mc_launch_spec(&offline_acct, checked[i], "36", "/cp", "/game",
                           "/assets", "/natives", "/tmp", &off, true);
            assert(has_opt(off.game_args, "--offlineDeveloperMode"));
            McLaunchSpec explicit_off;
            mc_launch_spec(&offline_acct, checked[i], "36", "/cp", "/game",
                           "/assets", "/natives", "/tmp", &explicit_off, true,
                           0, NULL, 0, 0);
            assert(explicit_off.game_args == off.game_args);
            assert(explicit_off.jvm_opts == off.jvm_opts);
            mc_launch_spec(&offline_acct, checked[i], "36", "/cp", "/game",
                           "/assets", "/natives", "/tmp", &on, true,
                           0, NULL, 0, 1);
            assert(!has_opt(on.game_args, "--offlineDeveloperMode"));
            assert(on.jvm_opts == off.jvm_opts);
            std::vector<std::string> expected;
            for (size_t a = 0; a < off.game_args.size(); a++)
                if (off.game_args[a] != "--offlineDeveloperMode")
                    expected.push_back(off.game_args[a]);
            assert(on.game_args == expected);
            McLaunchSpec online;
            mc_launch_spec(&offline_acct, checked[i], "36", "/cp", "/game",
                           "/assets", "/natives", "/tmp", &online, false,
                           0, NULL, 0, 1);
            McLaunchSpec online_off;
            mc_launch_spec(&offline_acct, checked[i], "36", "/cp", "/game",
                           "/assets", "/natives", "/tmp", &online_off, false);
            assert(online.game_args == online_off.game_args);
            assert(online.jvm_opts == online_off.jvm_opts);
        }
        for (size_t i = 0; i < sizeof(unchecked) / sizeof(unchecked[0]); i++) {
            McLaunchSpec off, on;
            mc_launch_spec(&offline_acct, unchecked[i], "36", "/cp", "/game",
                           "/assets", "/natives", "/tmp", &off, true);
            mc_launch_spec(&offline_acct, unchecked[i], "36", "/cp", "/game",
                           "/assets", "/natives", "/tmp", &on, true,
                           0, NULL, 0, 1);
            assert(has_opt(on.game_args, "--offlineDeveloperMode"));
            assert(on.game_args == off.game_args);
            assert(on.jvm_opts == off.jvm_opts);
        }
    }

    // Optional clientId/xuid are passed when present.
    snprintf(acct.client_id, sizeof(acct.client_id), "cid-9");
    snprintf(acct.xuid, sizeof(acct.xuid), "xuid-7");
    mc_launch_spec(&acct, "26.4", "36", "/cp", "/game", "/assets", "/natives", "/tmp", &spec, false);
    assert(strcmp(arg_val(spec.game_args, "--clientId"), "cid-9") == 0);
    assert(strcmp(arg_val(spec.game_args, "--xuid"), "xuid-7") == 0);
    assert(spec.main_class == "net.minecraft.client.main.Main");

    // Per-profile RAM and extra JVM options: -Xmx substitution, token
    // validation/reserved-flag rejection, ordering before required options, and
    // Fabric compatibility (mainClass/classpath/fabric args untouched).
    {
        std::vector<std::string> toks;
        char perr[128] = "";
        assert(mc_launch_parse_jvm_args("-XX:+UseSerialGC -Dfoo=bar", &toks, perr, sizeof(perr)));
        assert(toks.size() == 2 && toks[0] == "-XX:+UseSerialGC" && toks[1] == "-Dfoo=bar");
        assert(mc_launch_parse_jvm_args("", &toks, perr, sizeof(perr)) && toks.empty());
        assert(mc_launch_parse_jvm_args("   ", &toks, perr, sizeof(perr)) && toks.empty());
        assert(!mc_launch_parse_jvm_args("foo", &toks, perr, sizeof(perr)));
        assert(!mc_launch_parse_jvm_args("-Xmx1024M", &toks, perr, sizeof(perr)));
        assert(!mc_launch_parse_jvm_args("-Xms256M", &toks, perr, sizeof(perr)));
        assert(!mc_launch_parse_jvm_args("-Djava.class.path=/x", &toks, perr, sizeof(perr)));
        assert(!mc_launch_parse_jvm_args("-Djava.library.path=/x", &toks, perr, sizeof(perr)));
        assert(!mc_launch_parse_jvm_args("-Dos.name=Linux", &toks, perr, sizeof(perr)));
        assert(!mc_launch_parse_jvm_args("-cp", &toks, perr, sizeof(perr)));
        assert(!mc_launch_parse_jvm_args("--patch-module=x", &toks, perr, sizeof(perr)));
        assert(!mc_launch_parse_jvm_args("-Dfoo=bar|bad", &toks, perr, sizeof(perr)));
        assert(!mc_launch_parse_jvm_args("-Dfoo=bar\n-Xmx1M", &toks, perr, sizeof(perr)));
        assert(!mc_launch_parse_jvm_args("-XX:MaxHeapSize=1g", &toks, perr, sizeof(perr)));
        assert(!mc_launch_parse_jvm_args("-Djna.library.path=/x", &toks, perr, sizeof(perr)));
        assert(!mc_launch_parse_jvm_args("-Dorg.lwjgl.librarypath=/x", &toks, perr, sizeof(perr)));
        assert(!mc_launch_parse_jvm_args("--enable-native-access=ALL-UNNAMED", &toks, perr, sizeof(perr)));
        assert(!mc_launch_parse_jvm_args("--sun-misc-unsafe-memory-access=allow", &toks, perr, sizeof(perr)));
        // At most 8 extra JVM option tokens are accepted.
        assert(!mc_launch_parse_jvm_args(
            "-Da=1 -Db=2 -Dc=3 -Dd=4 -De=5 -Df=6 -Dg=7 -Dh=8 -Di=9",
            &toks, perr, sizeof(perr)));
        assert(mc_launch_parse_jvm_args(
            "-Da=1 -Db=2 -Dc=3 -Dd=4 -De=5 -Df=6 -Dg=7 -Dh=8",
            &toks, perr, sizeof(perr)) && toks.size() == 8);

        McLaunchSpec pspec;
        mc_launch_spec(&acct, "26.4", "36", "/cp", "/game", "/assets",
                       "/natives", "/tmp", &pspec, false, 1024,
                       "-XX:+UseSerialGC -Dfoo=bar");
        assert(has_opt(pspec.jvm_opts, "-Xmx1024M"));
        assert(!has_opt(pspec.jvm_opts, "-Xmx768M"));
        assert(!has_opt(pspec.jvm_opts, "-Xmx1280M"));
        assert(has_opt(pspec.jvm_opts, "-XX:+UseSerialGC"));
        assert(has_opt(pspec.jvm_opts, "-Dfoo=bar"));
        size_t idx_extra = 0, idx_cp = 9999;
        for (size_t i = 0; i < pspec.jvm_opts.size(); i++) {
            if (pspec.jvm_opts[i] == "-XX:+UseSerialGC") idx_extra = i;
            if (pspec.jvm_opts[i] == "-Djava.class.path=/cp") idx_cp = i;
        }
        assert(idx_extra > 0 && idx_extra < idx_cp);
        assert(pspec.main_class == "net.minecraft.client.main.Main");
        assert(has_opt(pspec.jvm_opts, "-Djava.class.path=/cp"));

        // Default/invalid RAM keeps 768M; invalid args are ignored safely.
        McLaunchSpec dspec;
        mc_launch_spec(&acct, "26.4", "36", "/cp", "/game", "/assets",
                       "/natives", "/tmp", &dspec, false, 0, NULL);
        assert(has_opt(dspec.jvm_opts, "-Xmx768M"));
        mc_launch_spec(&acct, "26.4", "36", "/cp", "/game", "/assets",
                       "/natives", "/tmp", &dspec, false, 200, "-Xmx2048M");
        assert(has_opt(dspec.jvm_opts, "-Xmx768M"));
        assert(!has_opt(dspec.jvm_opts, "-Xmx2048M"));
        mc_launch_spec(&acct, "26.4", "36", "/cp", "/game", "/assets",
                       "/natives", "/tmp", &dspec, false, 1536, "-XX:+UseSerialGC");
        assert(has_opt(dspec.jvm_opts, "-Xmx1536M"));

        // Fabric launch shape: profile args stay before required options, and
        // the caller-appended Fabric mainClass/jvm args remain intact.
        McLaunchSpec fspec;
        mc_launch_spec(&acct, "26.4", "36", "/cp:/fabric/lib.jar", "/game",
                       "/assets", "/natives", "/tmp", &fspec, false, 1024,
                       "-XX:+UseSerialGC");
        fspec.main_class = "net.fabricmc.loader.impl.launch.knot.KnotClient";
        fspec.jvm_opts.push_back("-DFabricMcEmu=net.minecraft.client.main.Main");
        assert(fspec.main_class == "net.fabricmc.loader.impl.launch.knot.KnotClient");
        assert(has_opt(fspec.jvm_opts, "-Djava.class.path=/cp:/fabric/lib.jar"));
        assert(has_opt(fspec.jvm_opts, "-DFabricMcEmu=net.minecraft.client.main.Main"));
        assert(has_opt(fspec.jvm_opts, "-Xmx1024M"));
    }

    // Performance options: fast clouds/filtering, CPU-heavy distances capped,
    // preset switched to custom so Options.load doesn't reset them.
    {
        std::string optpath = std::string(BASE) + "/options.txt";
        write_file(optpath.c_str(),
            "version:5136\n"
            "ao:false\n"
            "preferredGraphicsBackend:\"opengl\"\n"
            "graphicsPreset:\"fancy\"\n"
            "renderDistance:16\n"
            "simulationDistance:12\n"
            "prioritizeChunkUpdates:1\n"
            "gamma:0.5\n"
            "key_key.attack:key.mouse.left\n");
        char oerr[128] = "";
        assert(mc_options_apply_perf(optpath.c_str(), oerr, sizeof(oerr)));
        unsigned short optmode = 0;
        assert(tessel_stat_mode(optpath.c_str(), &optmode) &&
               (optmode & 0777) == 0666);
        FILE *of = fopen(optpath.c_str(), "rb");
        assert(of);
        char obuf[8192];
        size_t on = fread(obuf, 1, sizeof(obuf) - 1, of);
        fclose(of);
        obuf[on] = '\0';
        std::string text(obuf);
        assert(text.find("version:5136\n") != std::string::npos);
        assert(text.find("preferredGraphicsBackend:\"vulkan\"\n") != std::string::npos);
        assert(text.find("preferredGraphicsBackend:\"opengl\"") == std::string::npos);
        assert(text.find("graphicsPreset:\"custom\"\n") != std::string::npos);
        assert(text.find("renderDistance:6\n") != std::string::npos);
        assert(text.find("simulationDistance:5\n") != std::string::npos);
        assert(text.find("prioritizeChunkUpdates:0\n") != std::string::npos);
        assert(text.find("inactivityFpsLimit:\"minimized\"\n") != std::string::npos);
        assert(text.find("ao:true\n") != std::string::npos);
        assert(text.find("entityShadows:true\n") != std::string::npos);
        assert(text.find("renderClouds:\"fast\"\n") != std::string::npos);
        assert(text.find("biomeBlendRadius:0\n") != std::string::npos);
        assert(text.find("textureFiltering:2\n") != std::string::npos);
        assert(text.find("mipmapLevels:4\n") != std::string::npos);
        assert(text.find("gamma:0.5\n") != std::string::npos);
        assert(text.find("key_key.attack:key.mouse.left\n") != std::string::npos);
        // Missing options.txt is created with console-friendly defaults so
        // first launch (notably 1.18.2) does not start with 12/16 chunks,
        // Fancy graphics and a 120 FPS cap.
        std::string fresh = std::string(BASE) + "/no-options.txt";
        unlink(fresh.c_str());
        assert(mc_options_apply_perf(fresh.c_str(), oerr, sizeof(oerr),
                                     MC_NATIVE_GLFW_321));
        assert(tessel_stat_mode(fresh.c_str(), &optmode) &&
               (optmode & 0777) == 0666);
        std::string fresh_text = read_file(fresh.c_str());
        assert(fresh_text.find("renderDistance:6\n") != std::string::npos);
        assert(fresh_text.find("simulationDistance:5\n") != std::string::npos);
        assert(fresh_text.find("maxFps:60\n") != std::string::npos);
        assert(fresh_text.find("graphicsPreset:\"custom\"\n") != std::string::npos);
        assert(fresh_text.find("preferredGraphicsBackend:\"opengl\"\n") != std::string::npos);
        assert(fresh_text.find("ao:true\n") != std::string::npos);
        assert(fresh_text.find("mipmapLevels:4\n") != std::string::npos);
        unlink(fresh.c_str());
        unlink(optpath.c_str());
    }

    // Plan-aware graphics backend: experimental GLFW plans select OpenGL,
    // while modern SDL and the hardware-confirmed legacy 3.2.2 keep Vulkan.
    {
        const McNativePlan glfw_plans[] = {
            MC_NATIVE_GLFW_316, MC_NATIVE_GLFW_321, MC_NATIVE_GLFW_331,
            MC_NATIVE_GLFW_332, MC_NATIVE_GLFW_333, MC_NATIVE_GLFW_341,
        };
        std::string p = std::string(BASE) + "/options_plan.txt";
        char e[128] = "";
        for (size_t i = 0; i < sizeof(glfw_plans) / sizeof(glfw_plans[0]); i++) {
            write_file(p.c_str(),
                       "preferredGraphicsBackend:\"vulkan\"\n"
                       "graphicsPreset:\"fancy\"\n");
            assert(mc_options_apply_perf(p.c_str(), e, sizeof(e), glfw_plans[i]));
            std::string text = read_file(p.c_str());
            assert(text.find("preferredGraphicsBackend:\"opengl\"\n") != std::string::npos);
            assert(text.find("preferredGraphicsBackend:\"vulkan\"") == std::string::npos);
            assert(text.find("graphicsPreset:\"custom\"\n") != std::string::npos);
            assert(text.find("renderDistance:6\n") != std::string::npos);
        }
        // Stage B: 26.2 selects Vulkan while 26.1 stays on OpenGL.
        write_file(p.c_str(), "preferredGraphicsBackend:\"opengl\"\n");
        assert(mc_options_apply_perf(p.c_str(), e, sizeof(e),
                                     MC_NATIVE_GLFW_341, "26.2"));
        std::string glfw262_text = read_file(p.c_str());
        assert(glfw262_text.find("preferredGraphicsBackend:\"vulkan\"\n") !=
               std::string::npos);
        assert(glfw262_text.find("preferredGraphicsBackend:\"opengl\"") ==
               std::string::npos);
        write_file(p.c_str(), "preferredGraphicsBackend:\"opengl\"\n");
        assert(mc_options_apply_perf(p.c_str(), e, sizeof(e),
                                     MC_NATIVE_GLFW_341, "26.2-snapshot-1"));
        glfw262_text = read_file(p.c_str());
        assert(glfw262_text.find("preferredGraphicsBackend:\"vulkan\"\n") !=
               std::string::npos);
        static const char *const SNAP263_OPT[] = {
            "26.3-snapshot-1", "26.3-snapshot-2", "26.3-snapshot-3",
        };
        for (size_t i = 0; i < sizeof(SNAP263_OPT) / sizeof(SNAP263_OPT[0]); i++) {
            write_file(p.c_str(), "preferredGraphicsBackend:\"opengl\"\n");
            assert(mc_options_apply_perf(p.c_str(), e, sizeof(e),
                                         MC_NATIVE_GLFW_341, SNAP263_OPT[i]));
            glfw262_text = read_file(p.c_str());
            assert(glfw262_text.find("preferredGraphicsBackend:\"vulkan\"\n") !=
                   std::string::npos);
            assert(glfw262_text.find("preferredGraphicsBackend:\"opengl\"") ==
                   std::string::npos);
        }
        write_file(p.c_str(), "preferredGraphicsBackend:\"vulkan\"\n");
        assert(mc_options_apply_perf(p.c_str(), e, sizeof(e),
                                     MC_NATIVE_GLFW_341, "26.1"));
        std::string glfw341_text = read_file(p.c_str());
        assert(glfw341_text.find("preferredGraphicsBackend:\"opengl\"\n") !=
               std::string::npos);
        assert(glfw341_text.find("preferredGraphicsBackend:\"vulkan\"") ==
               std::string::npos);
        write_file(p.c_str(), "preferredGraphicsBackend:\"opengl\"\n");
        assert(mc_options_apply_perf(p.c_str(), e, sizeof(e), MC_NATIVE_MODERN_SDL));
        std::string text = read_file(p.c_str());
        assert(text.find("preferredGraphicsBackend:\"vulkan\"\n") != std::string::npos);

        // Stage B: default 26.4.1 options stay byte-identical to today's
        // output; only the opt-in OpenGL backend selects "opengl".
        const char *seed =
            "preferredGraphicsBackend:\"opengl\"\n"
            "graphicsPreset:\"fancy\"\n"
            "renderDistance:16\n";
        write_file(p.c_str(), seed);
        assert(mc_options_apply_perf(p.c_str(), e, sizeof(e),
                                     MC_NATIVE_MODERN_SDL, "26.4.1"));
        std::string v2641_default_opts = read_file(p.c_str());
        assert(v2641_default_opts.find("preferredGraphicsBackend:\"vulkan\"\n") !=
               std::string::npos);
        assert(v2641_default_opts.find("preferredGraphicsBackend:\"opengl\"") ==
               std::string::npos);
        write_file(p.c_str(), seed);
        assert(mc_options_apply_perf(p.c_str(), e, sizeof(e),
                                     MC_NATIVE_MODERN_SDL, "26.4.1", 0));
        assert(read_file(p.c_str()) == v2641_default_opts);
        write_file(p.c_str(), seed);
        assert(mc_options_apply_perf(p.c_str(), e, sizeof(e),
                                     MC_NATIVE_MODERN_SDL, "26.4.1", 1));
        std::string v2641_gl_opts = read_file(p.c_str());
        assert(v2641_gl_opts.find("preferredGraphicsBackend:\"opengl\"\n") !=
               std::string::npos);
        assert(v2641_gl_opts.find("preferredGraphicsBackend:\"vulkan\"") ==
               std::string::npos);
        // Opt-in flag is ignored for non-viable versions.
        write_file(p.c_str(), seed);
        assert(mc_options_apply_perf(p.c_str(), e, sizeof(e),
                                     MC_NATIVE_MODERN_SDL, "26.4", 1));
        assert(read_file(p.c_str()) == v2641_default_opts);
        write_file(p.c_str(), seed);
        assert(mc_options_apply_perf(p.c_str(), e, sizeof(e),
                                     MC_NATIVE_MODERN_SDL, "26.1", 1));
        assert(read_file(p.c_str()) == v2641_default_opts);

        write_file(p.c_str(), "preferredGraphicsBackend:\"opengl\"\n");
        assert(mc_options_apply_perf(p.c_str(), e, sizeof(e), MC_NATIVE_LEGACY_322));
        text = read_file(p.c_str());
        assert(text.find("preferredGraphicsBackend:\"vulkan\"\n") != std::string::npos);
        // LWJGL 2 plans prefer OpenGL (legacy fixed-function via Mesa zink).
        write_file(p.c_str(), "preferredGraphicsBackend:\"vulkan\"\n");
        assert(mc_options_apply_perf(p.c_str(), e, sizeof(e), MC_NATIVE_LWJGL2));
        text = read_file(p.c_str());
        assert(text.find("preferredGraphicsBackend:\"opengl\"\n") != std::string::npos);
        assert(text.find("preferredGraphicsBackend:\"vulkan\"") == std::string::npos);
        // Pre-1.6 options use legacy keys and update existing lines in place.
        write_file(p.c_str(), "viewDistance:0\nfpsLimit:120\n");
        assert(mc_options_apply_perf(p.c_str(), e, sizeof(e),
                                     MC_NATIVE_LWJGL2, "1.5.2"));
        text = read_file(p.c_str());
        assert(text.find("viewDistance:2\n") != std::string::npos);
        assert(text.find("fpsLimit:60\n") != std::string::npos);
        assert(text.find("fancyGraphics:true\n") != std::string::npos);
        assert(text.find("enableVsync:true\n") != std::string::npos);
        assert(text.find("ao:true\n") != std::string::npos);
        assert(text.find("particles:2\n") != std::string::npos);
        assert(text.find("snooperEnabled:false\n") != std::string::npos);
        // Confirmed 1.6.4 does not get the legacy-only keys.
        write_file(p.c_str(), "viewDistance:0\n");
        assert(mc_options_apply_perf(p.c_str(), e, sizeof(e),
                                     MC_NATIVE_LWJGL2, "1.6.4"));
        text = read_file(p.c_str());
        assert(text.find("fpsLimit:60") == std::string::npos);
        assert(text.find("viewDistance:0\n") != std::string::npos);
        unlink(p.c_str());
    }

    // Legacy LWJGL 2 metadata expansion, compat classpath/AWT flags and
    // virtual asset directory selection.
    {
        McLaunchMetadata meta;
        memset(&meta, 0, sizeof(meta));
        snprintf(meta.main_class, sizeof(meta.main_class),
                 "net.minecraft.client.main.Main");
        snprintf(meta.minecraft_arguments, sizeof(meta.minecraft_arguments),
                 "--username ${auth_player_name} --session ${auth_session} "
                 "--version ${version_name} --gameDir ${game_directory} "
                 "--assetsDir ${game_assets}");
        McAccount l2acct;
        memset(&l2acct, 0, sizeof(l2acct));
        snprintf(l2acct.name, sizeof(l2acct.name), "L2Player");
        snprintf(l2acct.id, sizeof(l2acct.id), "uuid-l2");
        snprintf(l2acct.access_token, sizeof(l2acct.access_token), "SECRET-L2");
        McLaunchSpec l2;
        char lerr[160] = "";
        assert(mc_launch_spec_lwjgl2(
            &l2acct, "1.6.4", "legacy", "/libs/a.jar:/client.jar",
            "/games/l2", "/data/tessel/assets/virtual/legacy",
            "/data/tessel/natives-lwjgl/2.9.x", "/tmp/l2", &meta, &l2, false,
            1024, "-XX:+UseSerialGC", lerr, sizeof(lerr)));
        assert(l2.main_class == "net.minecraft.client.main.Main");
        assert(has_opt(l2.jvm_opts, "-Dos.name=FreeBSD"));
        assert(has_opt(l2.jvm_opts, "-Xmx1024M"));
        assert(has_opt(l2.jvm_opts, "-XX:+UseSerialGC"));
        assert(has_opt(l2.jvm_opts,
            "-Djava.class.path=/data/tessel/natives-lwjgl/2.9.x/tessel-lwjgl2-compat.jar:/libs/a.jar:/client.jar"));
        assert(has_opt(l2.jvm_opts,
            "-Djava.library.path=/data/tessel/natives-lwjgl/2.9.x"));
        assert(has_opt(l2.jvm_opts,
            "-Djna.boot.library.path=/data/tessel/natives-lwjgl/2.9.x"));
        assert(has_opt(l2.jvm_opts,
            "-Djna.library.path=/data/tessel/natives-lwjgl/2.9.x"));
        assert(has_opt(l2.jvm_opts,
            "-Dorg.lwjgl.librarypath=/data/tessel/natives-lwjgl/2.9.x"));
        assert(has_opt(l2.jvm_opts, "-Djna.tmpdir=/tmp/l2/jna"));
        assert(has_opt(l2.jvm_opts, "-Dio.netty.native.workdir=/tmp/l2/netty"));
        assert(has_opt(l2.jvm_opts, "-XX:StackShadowPages=32"));
        assert(has_opt(l2.jvm_opts,
            "--sun-misc-unsafe-memory-access=allow"));
        assert(has_opt(l2.jvm_opts, "--enable-native-access=ALL-UNNAMED"));
        assert(has_opt(l2.jvm_opts,
            "--add-exports=java.base/jdk.internal.misc=ALL-UNNAMED"));
        assert(has_opt(l2.jvm_opts,
            "--add-opens=java.base/java.nio=ALL-UNNAMED"));
        assert(has_opt(l2.jvm_opts,
            "--add-exports=java.desktop/sun.java2d=ALL-UNNAMED"));
        assert(has_opt(l2.jvm_opts, "-Djava.awt.headless=false"));
        assert(has_opt(l2.jvm_opts,
            "-Dorbis.awt.toolkit=org.tessel.compat.TesselToolkit"));
        assert(has_opt(l2.jvm_opts,
            "-Dorbis.awt.graphicsenv=org.tessel.compat.TesselGraphicsEnvironment"));
        assert(!has_opt(l2.jvm_opts, "-Djava.awt.headless=true"));
        assert(has_opt(l2.jvm_opts, "-Dminecraft.launcher.brand=tessel"));
        assert(has_opt(l2.jvm_opts, "-Dminecraft.launcher.version=1.29"));
        assert(strcmp(arg_val(l2.game_args, "--username"), "L2Player") == 0);
        assert(strcmp(arg_val(l2.game_args, "--session"),
                      "token:SECRET-L2:uuid-l2") == 0);
        assert(strcmp(arg_val(l2.game_args, "--version"), "1.6.4") == 0);
        assert(strcmp(arg_val(l2.game_args, "--gameDir"), "/games/l2") == 0);
        assert(strcmp(arg_val(l2.game_args, "--assetsDir"),
                      "/data/tessel/assets/virtual/legacy") == 0);
        assert(strcmp(arg_val(l2.game_args, "--width"), "1920") == 0);
        assert(strcmp(arg_val(l2.game_args, "--height"), "1080") == 0);

        // Pre-1.6 (1.0-1.5.2) uses the owned LegacyLaunch instead of the
        // Java 25-incompatible launchwrapper/AWT main; arguments stay the
        // legacy positional username/session + --gameDir/--assetsDir form.
        {
            McLaunchMetadata oldmeta;
            memset(&oldmeta, 0, sizeof(oldmeta));
            snprintf(oldmeta.main_class, sizeof(oldmeta.main_class),
                     "net.minecraft.launchwrapper.Launch");
            snprintf(oldmeta.minecraft_arguments,
                     sizeof(oldmeta.minecraft_arguments),
                     "${auth_player_name} ${auth_session} --gameDir "
                     "${game_directory} --assetsDir ${game_assets}");
            McLaunchSpec old;
            assert(mc_launch_spec_lwjgl2(
                &l2acct, "1.5.2", "pre-1.6", "/cp", "/games/old",
                "/data/tessel/assets/virtual/pre-1.6",
                "/data/tessel/natives-lwjgl/2.9.x", "/tmp/l2", &oldmeta,
                &old, true, 0, NULL, lerr, sizeof(lerr)));
            assert(old.main_class == "org.tessel.compat.LegacyLaunch");
            assert(has_opt(old.jvm_opts,
                "--patch-module=java.desktop=/data/tessel/jdkpatch/desktop"));
            assert(!has_opt(l2.jvm_opts,
                "--patch-module=java.desktop=/data/tessel/jdkpatch/desktop"));
            assert(strcmp(arg_val(old.game_args, "--gameDir"), "/games/old") == 0);
            assert(strcmp(arg_val(old.game_args, "--assetsDir"),
                          "/data/tessel/assets/virtual/pre-1.6") == 0);
            assert(strcmp(arg_val(old.game_args, "--width"), "1920") == 0);
            assert(strcmp(arg_val(old.game_args, "--height"), "1080") == 0);
            assert(old.game_args.size() >= 2);
            assert(old.game_args[0] == "L2Player");
            assert(old.game_args[1] == "0");
            // Even an online account must not send a modern token to the dead
            // pre-1.6 legacy session protocol.
            McLaunchSpec oldon;
            assert(mc_launch_spec_lwjgl2(
                &l2acct, "1.5.2", "pre-1.6", "/cp", "/games/old",
                "/data/tessel/assets/virtual/pre-1.6",
                "/data/tessel/natives-lwjgl/2.9.x", "/tmp/l2", &oldmeta,
                &oldon, false, 0, NULL, lerr, sizeof(lerr)));
            assert(oldon.game_args[1] == "0");
        }

        // 1.12.2 template with offline mode: session/access token "0", user
        // properties "{}", user type legacy and versionType offline.
        snprintf(meta.minecraft_arguments, sizeof(meta.minecraft_arguments),
                 "--username ${auth_player_name} --version ${version_name} "
                 "--gameDir ${game_directory} --assetsDir ${assets_root} "
                 "--assetIndex ${assets_index_name} --uuid ${auth_uuid} "
                 "--accessToken ${auth_access_token} "
                 "--userProperties ${user_properties} "
                 "--userType ${user_type} --versionType ${version_type}");
        McLaunchSpec l2off;
        assert(mc_launch_spec_lwjgl2(
            &l2acct, "1.12.2", "1.12", "/cp", "/games/l2",
            "/data/tessel/assets", "/data/tessel/natives-lwjgl/2.9.x",
            "/tmp/l2", &meta, &l2off, true, 0, NULL, lerr, sizeof(lerr)));
        assert(strcmp(arg_val(l2off.game_args, "--version"), "1.12.2") == 0);
        assert(strcmp(arg_val(l2off.game_args, "--assetsDir"),
                      "/data/tessel/assets") == 0);
        assert(strcmp(arg_val(l2off.game_args, "--assetIndex"), "1.12") == 0);
        assert(strcmp(arg_val(l2off.game_args, "--uuid"), "uuid-l2") == 0);
        assert(strcmp(arg_val(l2off.game_args, "--accessToken"), "0") == 0);
        assert(strcmp(arg_val(l2off.game_args, "--userProperties"), "{}") == 0);
        assert(strcmp(arg_val(l2off.game_args, "--userType"), "legacy") == 0);
        assert(strcmp(arg_val(l2off.game_args, "--versionType"), "offline") == 0);
        assert(strcmp(arg_val(l2off.game_args, "--width"), "1920") == 0);
        assert(strcmp(arg_val(l2off.game_args, "--height"), "1080") == 0);
        // Online session placeholder uses token:<token>:<uuid>.
        McLaunchMetadata meta_session;
        memset(&meta_session, 0, sizeof(meta_session));
        snprintf(meta_session.main_class, sizeof(meta_session.main_class),
                 "net.minecraft.client.main.Main");
        snprintf(meta_session.minecraft_arguments,
                 sizeof(meta_session.minecraft_arguments),
                 "--session ${auth_session} --userType ${user_type} "
                 "--versionType ${version_type}");
        McLaunchSpec l2on;
        assert(mc_launch_spec_lwjgl2(
            &l2acct, "1.7.10", "1.7.10", "/cp", "/game", "/assets",
            "/natives", "/tmp", &meta_session, &l2on, false, 0, NULL, lerr,
            sizeof(lerr)));
        assert(strcmp(arg_val(l2on.game_args, "--session"),
                      "token:SECRET-L2:uuid-l2") == 0);
        assert(strcmp(arg_val(l2on.game_args, "--userType"), "legacy") == 0);
        assert(strcmp(arg_val(l2on.game_args, "--versionType"), "release") == 0);
        // Templates that already pass width/height are not duplicated.
        snprintf(meta_session.minecraft_arguments,
                 sizeof(meta_session.minecraft_arguments),
                 "--username ${auth_player_name} --width 1280 --height 720");
        assert(mc_launch_spec_lwjgl2(
            &l2acct, "1.7.10", "1.7.10", "/cp", "/game", "/assets",
            "/natives", "/tmp", &meta_session, &l2on, false, 0, NULL, lerr,
            sizeof(lerr)));
        assert(strcmp(arg_val(l2on.game_args, "--width"), "1280") == 0);
        assert(strcmp(arg_val(l2on.game_args, "--height"), "720") == 0);
        int width_count = 0;
        for (size_t i = 0; i < l2on.game_args.size(); i++)
            if (l2on.game_args[i] == "--width") width_count++;
        assert(width_count == 1);
        // Unknown/unterminated placeholders reject without leaking token.
        snprintf(meta_session.minecraft_arguments,
                 sizeof(meta_session.minecraft_arguments),
                 "--accessToken ${auth_access_token} --bad ${unknown}");
        char bad_err[160] = "";
        assert(!mc_launch_spec_lwjgl2(
            &l2acct, "1.7.10", "1.7.10", "/cp", "/game", "/assets",
            "/natives", "/tmp", &meta_session, &l2on, false, 0, NULL,
            bad_err, sizeof(bad_err)));
        assert(strstr(bad_err, "placeholder") != NULL);
        assert(strstr(bad_err, "SECRET-L2") == NULL);
        snprintf(meta_session.minecraft_arguments,
                 sizeof(meta_session.minecraft_arguments),
                 "--x ${unterminated");
        assert(!mc_launch_spec_lwjgl2(
            &l2acct, "1.7.10", "1.7.10", "/cp", "/game", "/assets",
            "/natives", "/tmp", &meta_session, &l2on, false, 0, NULL,
            bad_err, sizeof(bad_err)));
        assert(strstr(bad_err, "unterminated") != NULL);
        meta_session.main_class[0] = '\0';
        assert(!mc_launch_spec_lwjgl2(
            &l2acct, "1.7.10", "1.7.10", "/cp", "/game", "/assets",
            "/natives", "/tmp", &meta_session, &l2on, false, 0, NULL,
            bad_err, sizeof(bad_err)));
        assert(strstr(bad_err, "metadata") != NULL);

        char ad[128] = "";
        assert(mc_launch_assets_dir("/data/tessel/assets", "legacy", false, ad,
                                    sizeof(ad)));
        assert(strcmp(ad, "/data/tessel/assets") == 0);
        assert(mc_launch_assets_dir("/data/tessel/assets", "legacy", true, ad,
                                    sizeof(ad)));
        assert(strcmp(ad, "/data/tessel/assets/virtual/legacy") == 0);
        assert(!mc_launch_assets_dir("/data/tessel/assets", "../evil", true, ad,
                                     sizeof(ad)));
        assert(ad[0] == '\0');
        assert(!mc_launch_assets_dir(NULL, "legacy", false, ad, sizeof(ad)));
        assert(!mc_launch_assets_dir("/data/tessel/assets", "legacy", true, ad,
                                     5));
    }

    // Duplicate keys, CRLF input, no trailing newline, and empty files.
    {
        std::string p = std::string(BASE) + "/options_dup.txt";
        write_file(p.c_str(),
            "renderDistance:16\r\n"
            "renderDistance:12\r\n"
            "ao:false\n"
            "gamma:0.5\r\n"
            "customKey:value");
        char e[128] = "";
        assert(mc_options_apply_perf(p.c_str(), e, sizeof(e)));
        std::string text = read_file(p.c_str());
        assert(text.find("renderDistance:16") == std::string::npos);
        assert(text.find("renderDistance:12") == std::string::npos);
        size_t r1 = text.find("renderDistance:6\n");
        assert(r1 != std::string::npos);
        assert(text.find("renderDistance:6\n", r1 + 1) != std::string::npos);
        assert(text.find("gamma:0.5\r\n") != std::string::npos);
        assert(text.find("customKey:value\n") != std::string::npos);
        assert(!text.empty() && text.back() == '\n');

        write_file(p.c_str(), "");
        assert(mc_options_apply_perf(p.c_str(), e, sizeof(e)));
        text = read_file(p.c_str());
        assert(text.find("preferredGraphicsBackend:\"vulkan\"\n") != std::string::npos);
        assert(text.find("graphicsPreset:\"custom\"\n") != std::string::npos);
        assert(text.find("renderDistance:6\n") != std::string::npos);
        assert(text.find("maxFps:60\n") != std::string::npos);
        unlink(p.c_str());
    }

    // Oversized options.txt (>4 MiB) is rejected.
    {
        std::string big = std::string(BASE) + "/options_too_big.txt";
        FILE *bf = fopen(big.c_str(), "wb");
        assert(bf);
        assert(fseek(bf, 4 * 1024 * 1024 + 1, SEEK_SET) == 0);
        fputc('\n', bf);
        fclose(bf);
        char e[128] = "";
        assert(!mc_options_apply_perf(big.c_str(), e, sizeof(e)));
        assert(strstr(e, "too large") != NULL);
        unlink(big.c_str());
    }

    // Per-profile performance presets: Balanced keeps today's exact values,
    // Low/Far adjust distances, Keep leaves the game's distance lines alone,
    // invalid values fall back to Balanced, and legacy keys keep working.
    {
        std::string p = std::string(BASE) + "/options_perf_presets.txt";
        char e[128] = "";
        auto apply_opts = [&](const char *seed, int preset, const char *ver) {
            write_file(p.c_str(), seed);
            assert(mc_options_apply_perf(p.c_str(), e, sizeof(e),
                                         MC_NATIVE_MODERN_SDL, ver, 0,
                                         preset));
            return read_file(p.c_str());
        };
        std::string t = apply_opts(
            "graphicsPreset:\"fancy\"\nrenderDistance:16\nsimulationDistance:12\n",
            PROFILE_PERF_BALANCED, "26.4.1");
        assert(t.find("renderDistance:6\n") != std::string::npos);
        assert(t.find("simulationDistance:5\n") != std::string::npos);
        assert(t.find("graphicsPreset:\"custom\"\n") != std::string::npos);
        t = apply_opts(
            "graphicsPreset:\"fancy\"\nrenderDistance:16\nsimulationDistance:12\n",
            PROFILE_PERF_LOW, "26.4.1");
        assert(t.find("renderDistance:4\n") != std::string::npos);
        assert(t.find("simulationDistance:3\n") != std::string::npos);
        assert(t.find("graphicsPreset:\"custom\"\n") != std::string::npos);
        t = apply_opts(
            "graphicsPreset:\"fancy\"\nrenderDistance:6\nsimulationDistance:5\n",
            PROFILE_PERF_FAR, "26.4.1");
        assert(t.find("renderDistance:10\n") != std::string::npos);
        assert(t.find("simulationDistance:8\n") != std::string::npos);
        // Keep my own: preserve existing lines and duplicates, never append
        // missing distance keys, but keep other console-friendly options.
        t = apply_opts(
            "graphicsPreset:\"fancy\"\nrenderDistance:16\nrenderDistance:12\nsimulationDistance:11\n",
            PROFILE_PERF_KEEP, "26.4.1");
        assert(t.find("renderDistance:16\n") != std::string::npos);
        assert(t.find("renderDistance:12\n") != std::string::npos);
        assert(t.find("simulationDistance:11\n") != std::string::npos);
        assert(t.find("simulationDistance:5") == std::string::npos);
        assert(t.find("maxFps:60\n") != std::string::npos);
        assert(t.find("graphicsPreset:\"custom\"\n") != std::string::npos);
        t = apply_opts("ao:false\n", PROFILE_PERF_KEEP, "26.4.1");
        assert(t.find("renderDistance:") == std::string::npos);
        assert(t.find("simulationDistance:") == std::string::npos);
        // Invalid preset behaves exactly like Balanced.
        t = apply_opts("renderDistance:32\nsimulationDistance:32\n", 999,
                       "26.4.1");
        assert(t.find("renderDistance:6\n") != std::string::npos);
        assert(t.find("simulationDistance:5\n") != std::string::npos);
        // Legacy pre-1.6 keys still work and follow the same presets.
        t = apply_opts("viewDistance:0\nfpsLimit:120\n",
                       PROFILE_PERF_BALANCED, "1.5.2");
        assert(t.find("viewDistance:2\n") != std::string::npos);
        assert(t.find("fpsLimit:60\n") != std::string::npos);
        assert(t.find("renderDistance:6\n") != std::string::npos);
        t = apply_opts("viewDistance:0\n", PROFILE_PERF_LOW, "1.5.2");
        assert(t.find("viewDistance:2\n") != std::string::npos);
        assert(t.find("renderDistance:4\n") != std::string::npos);
        assert(t.find("simulationDistance:3\n") != std::string::npos);
        t = apply_opts("viewDistance:0\n", PROFILE_PERF_FAR, "1.5.2");
        assert(t.find("viewDistance:1\n") != std::string::npos);
        assert(t.find("renderDistance:10\n") != std::string::npos);
        assert(t.find("simulationDistance:8\n") != std::string::npos);
        t = apply_opts("viewDistance:0\nrenderDistance:19\nsimulationDistance:14\n",
                       PROFILE_PERF_KEEP, "1.5.2");
        assert(t.find("viewDistance:0\n") != std::string::npos);
        assert(t.find("renderDistance:19\n") != std::string::npos);
        assert(t.find("simulationDistance:14\n") != std::string::npos);
        assert(t.find("fpsLimit:60\n") != std::string::npos);
        McOptionsPerfWritten written;
        assert(mc_options_perf_written("26.4.1", &written, PROFILE_PERF_LOW));
        assert(strcmp(written.render_value, "4") == 0);
        assert(strcmp(written.sim_value, "3") == 0);
        assert(mc_options_perf_written("26.4.1", &written, PROFILE_PERF_FAR));
        assert(strcmp(written.render_value, "10") == 0);
        assert(strcmp(written.sim_value, "8") == 0);
        assert(mc_options_perf_written("26.4.1", &written, PROFILE_PERF_KEEP));
        assert(strcmp(written.render_value, "kept") == 0);
        assert(strcmp(written.sim_value, "kept") == 0);
        assert(mc_options_perf_written("1.5.2", &written, 999));
        assert(strcmp(written.render_value, "6") == 0);
        assert(strcmp(written.sim_value, "5") == 0);
        unlink(p.c_str());
    }

    // Existing high renderDistance values are reduced, duplicate lines are
    // all rewritten, and the logged values come from the same option table.
    {
        std::string p = std::string(BASE) + "/options_32.txt";
        write_file(p.c_str(),
            "renderDistance:32\n"
            "simulationDistance:32\n"
            "renderDistance:12\n"
            "renderDistance:8\n");
        char e[128] = "";
        assert(mc_options_apply_perf(p.c_str(), e, sizeof(e)));
        std::string text = read_file(p.c_str());
        assert(text.find("renderDistance:32") == std::string::npos);
        assert(text.find("simulationDistance:32") == std::string::npos);
        assert(text.find("renderDistance:12") == std::string::npos);
        assert(text.find("renderDistance:8") == std::string::npos);
        size_t r1 = text.find("renderDistance:6\n");
        assert(r1 != std::string::npos);
        assert(text.find("renderDistance:6\n", r1 + 1) != std::string::npos);
        assert(text.find("renderDistance:6\n", r1 + 17) != std::string::npos);
        assert(text.find("simulationDistance:5\n") != std::string::npos);
        McOptionsPerfWritten written;
        assert(mc_options_perf_written(NULL, &written));
        assert(strcmp(written.render_key, "renderDistance") == 0);
        assert(strcmp(written.render_value, "6") == 0);
        assert(strcmp(written.sim_key, "simulationDistance") == 0);
        assert(strcmp(written.sim_value, "5") == 0);
        assert(mc_options_perf_written("1.5.2", &written));
        assert(strcmp(written.render_value, "6") == 0);
        assert(strcmp(written.sim_value, "5") == 0);
        assert(!mc_options_perf_written(NULL, NULL));
        unlink(p.c_str());
    }

    // Options patch failure cases keep the original file untouched and report
    // a specific reason for the launcher.log line and launch-screen notice.
    {
        char e[192] = "";
        assert(!mc_options_apply_perf(NULL, e, sizeof(e)));
        assert(strstr(e, "missing") != NULL);
        assert(!mc_options_apply_perf("", e, sizeof(e)));

        // Not a regular file.
        std::string dir = std::string(BASE) + "/options_is_dir";
        assert(mkdir(dir.c_str(), 0755) == 0);
        assert(!mc_options_apply_perf(dir.c_str(), e, sizeof(e)));
        assert(strstr(e, "not a regular file") != NULL);
        assert(rmdir(dir.c_str()) == 0);

        // Unreadable existing file (write-only mode passes the read-only check
        // and fails at open; mode 0000 would be classified read-only first).
        std::string unreadable = std::string(BASE) + "/options_unreadable.txt";
        write_file(unreadable.c_str(), "renderDistance:32\n");
        assert(chmod(unreadable.c_str(), 0200) == 0);
        assert(!mc_options_apply_perf(unreadable.c_str(), e, sizeof(e)));
        assert(strstr(e, "open failed") != NULL ||
               strstr(e, "Permission denied") != NULL);
        assert(chmod(unreadable.c_str(), 0644) == 0);
        assert(read_file(unreadable.c_str()) == "renderDistance:32\n");
        unlink(unreadable.c_str());

        // Read-only file is rejected instead of being silently replaced.
        std::string rofile = std::string(BASE) + "/options_readonly.txt";
        write_file(rofile.c_str(), "renderDistance:32\n");
        assert(chmod(rofile.c_str(), 0444) == 0);
        assert(!mc_options_apply_perf(rofile.c_str(), e, sizeof(e)));
        assert(strstr(e, "read-only") != NULL);
        assert(read_file(rofile.c_str()) == "renderDistance:32\n");
        assert(chmod(rofile.c_str(), 0644) == 0);
        unlink(rofile.c_str());

        // Read-only folder prevents the atomic temp file (and rename).
        std::string rodir = std::string(BASE) + "/options_ro_dir";
        assert(mkdir(rodir.c_str(), 0755) == 0);
        std::string roopt = rodir + "/options.txt";
        write_file(roopt.c_str(), "renderDistance:32\n");
        assert(chmod(roopt.c_str(), 0666) == 0);
        assert(chmod(rodir.c_str(), 0555) == 0);
        assert(!mc_options_apply_perf(roopt.c_str(), e, sizeof(e)));
        assert(strstr(e, "temp file unwritable") != NULL ||
               strstr(e, "Permission denied") != NULL);
        assert(chmod(rodir.c_str(), 0755) == 0);
        assert(read_file(roopt.c_str()) == "renderDistance:32\n");
        unlink(roopt.c_str());
        assert(rmdir(rodir.c_str()) == 0);

        // Overlong target name makes temp creation fail loudly.
        std::string longdir = std::string(BASE) + "/options_long_dir";
        assert(mkdir(longdir.c_str(), 0755) == 0);
        std::string longpath = longdir + "/" + std::string(250, 'a');
        assert(!mc_options_apply_perf(longpath.c_str(), e, sizeof(e)));
        assert(strstr(e, "temp file unwritable") != NULL);
        assert(rmdir(longdir.c_str()) == 0);
    }

    // LWJGL 2 sealed-jar unsealing keeps the official jar untouched and
    // rewrites only the derived classpath copy.
    {
        std::string udir = std::string(BASE) + "/lwjgl2_unseal";
        std::string utmp = udir + "/tmp";
        mkdir_p(utmp.c_str());
        auto wr16 = [](std::vector<unsigned char> &v, uint16_t x) {
            v.push_back((unsigned char)(x & 0xff));
            v.push_back((unsigned char)((x >> 8) & 0xff));
        };
        auto wr32 = [](std::vector<unsigned char> &v, uint32_t x) {
            for (int i = 0; i < 4; i++)
                v.push_back((unsigned char)((x >> (8 * i)) & 0xff));
        };
        auto crc32 = [](const std::string &s) {
            uint32_t c = 0xffffffffu;
            for (unsigned char ch : s) {
                c ^= ch;
                for (int k = 0; k < 8; k++)
                    c = (c >> 1) ^ (0xedb88320u & (0u - (c & 1u)));
            }
            return ~c;
        };
        struct TE { std::string name, data; };
        auto make_jar = [&](const std::string &path,
                            const std::vector<TE> &items) {
            std::vector<unsigned char> out;
            struct Rec { uint32_t off, crc, sz; std::string name; };
            std::vector<Rec> recs;
            for (const TE &it : items) {
                Rec r;
                r.off = (uint32_t)out.size();
                r.crc = crc32(it.data);
                r.sz = (uint32_t)it.data.size();
                r.name = it.name;
                wr32(out, 0x04034b50u); wr16(out, 20); wr16(out, 0);
                wr16(out, 0); wr16(out, 0); wr16(out, 0);
                wr32(out, r.crc); wr32(out, r.sz); wr32(out, r.sz);
                wr16(out, (uint16_t)it.name.size()); wr16(out, 0);
                out.insert(out.end(), it.name.begin(), it.name.end());
                out.insert(out.end(), it.data.begin(), it.data.end());
                recs.push_back(r);
            }
            uint32_t cd_off = (uint32_t)out.size();
            for (const Rec &r : recs) {
                wr32(out, 0x02014b50u); wr16(out, 0x031e); wr16(out, 20);
                wr16(out, 0); wr16(out, 0); wr16(out, 0); wr16(out, 0);
                wr32(out, r.crc); wr32(out, r.sz); wr32(out, r.sz);
                wr16(out, (uint16_t)r.name.size()); wr16(out, 0);
                wr16(out, 0); wr16(out, 0); wr16(out, 0); wr32(out, 0);
                wr32(out, r.off);
                out.insert(out.end(), r.name.begin(), r.name.end());
            }
            uint32_t cd_size = (uint32_t)out.size() - cd_off;
            wr32(out, 0x06054b50u); wr16(out, 0); wr16(out, 0);
            wr16(out, (uint16_t)recs.size()); wr16(out, (uint16_t)recs.size());
            wr32(out, cd_size); wr32(out, cd_off); wr16(out, 0);
            FILE *f = fopen(path.c_str(), "wb");
            assert(f);
            if (!out.empty())
                assert(fwrite(&out[0], 1, out.size(), f) == out.size());
            assert(fclose(f) == 0);
        };
        std::string sealed = udir + "/lwjgl-2.9.4-test.jar";
        std::string other = udir + "/other.jar";
        make_jar(sealed, {
            {"META-INF/MANIFEST.MF",
             "Manifest-Version: 1.0\r\nSealed: true\r\n\r\n"},
            {"org/lwjgl/Sys.class", "FAKE-SYS"},
            {"org/lwjgl/opengl/PeerInfo.class", "FAKE-PEER"},
            {"META-INF/CERT.SF", "SIG"},
        });
        make_jar(other, {{"com/example/X.class", "OTHER"}});
        std::string uin = other + ":" + sealed + ":/tmp/not-a-jar";
        std::string uout;
        char uerr[160] = "";
        assert(mc_lwjgl2_unseal_classpath(uin.c_str(), utmp.c_str(), &uout,
                                          uerr, sizeof(uerr)));
        assert(uout.find(other) == 0);
        assert(uout.find(sealed + ":") == std::string::npos);
        assert(uout.find("/lwjgl2-unsealed/") != std::string::npos);
        assert(uout.size() > 3 && uout.substr(uout.size() - 3) == "jar");
        size_t colon = uout.find(':');
        size_t colon2 = colon == std::string::npos ? colon
                                                    : uout.find(':', colon + 1);
        assert(colon2 != std::string::npos);
        std::string derived = uout.substr(colon + 1, colon2 - colon - 1);
        std::string dtext = read_file(derived.c_str());
        assert(dtext.find("Sealed: true") == std::string::npos);
        assert(dtext.find("Manifest-Version: 1.0") != std::string::npos);
        assert(dtext.find("org/lwjgl/Sys.class") != std::string::npos);
        assert(dtext.find("FAKE-SYS") != std::string::npos);
        assert(dtext.find("META-INF/CERT.SF") != std::string::npos);
        // Original official jar bytes stay unchanged.
        std::string stext = read_file(sealed.c_str());
        assert(stext.find("Sealed: true") != std::string::npos);
        // Invalid inputs are rejected with a short error.
        assert(!mc_lwjgl2_unseal_classpath(NULL, utmp.c_str(), &uout,
                                           uerr, sizeof(uerr)));
        unlink(sealed.c_str());
        unlink(other.c_str());
        unlink(derived.c_str());
        rmdir((utmp + "/lwjgl2-unsealed").c_str());
        rmdir(utmp.c_str());
        rmdir(udir.c_str());
    }
    // Symlinked options.txt is rejected without following or replacing it.
    {
        std::string target = std::string(BASE) + "/options_target.txt";
        std::string link = std::string(BASE) + "/options_link.txt";
        write_file(target.c_str(), "gamma:0.5\n");
        chmod(target.c_str(), 0644);
        unlink(link.c_str());
        assert(symlink(target.c_str(), link.c_str()) == 0);
        char e[128] = "";
        assert(!mc_options_apply_perf(link.c_str(), e, sizeof(e)));
        unsigned short tm = 0;
        assert(tessel_stat_mode(target.c_str(), &tm) && (tm & 0777) == 0644);
        assert(read_file(target.c_str()) == "gamma:0.5\n");
        unsigned short lm = 0;
        assert(tessel_lstat_mode(link.c_str(), &lm) && S_ISLNK((mode_t)lm));
        unlink(link.c_str());
        unlink(target.c_str());
    }

    unlink(accpath.c_str());
    unlink(badpath.c_str());
    unlink((libs + "/a.jar").c_str());
    unlink((libs + "/sub/b.jar").c_str());
    unlink((libs + "/bad-1.2-natives-linux.jar").c_str());
    unlink((libs + "/sub/bad-2-natives-linux.jar").c_str());
    unlink((libs + "/readme.txt").c_str());
    unlink(client.c_str());
    rmdir((libs + "/sub").c_str());
    rmdir(libs.c_str());
    rmdir(empty_libs.c_str());
    rmdir(BASE);
    puts("mc_launch_test: OK");
    return 0;
}
