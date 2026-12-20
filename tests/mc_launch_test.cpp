#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include "mc_launch.h"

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
    for (size_t i = 0; i + 1 < v.size(); i += 2)
        if (v[i] == key) return v[i + 1].c_str();
    return NULL;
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

    // Classpath scan: includes nested jars, drops *-natives-*.jar and non-jars,
    // appends client.jar last.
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
    std::string expect = libs + "/a.jar:" + libs + "/sub/b.jar:" + client;
    assert(cp == expect);

    assert(!mc_classpath_build("/tmp/tessel_launch_test/no-such-libs", client.c_str(), &cp, err, sizeof(err)));
    assert(strstr(err, "libraries directory missing") != NULL);
    assert(!mc_classpath_build(libs.c_str(), "/tmp/tessel_launch_test/no-client.jar", &cp, err, sizeof(err)));
    assert(strstr(err, "client.jar missing") != NULL);
    assert(!mc_classpath_build(empty_libs.c_str(), client.c_str(), &cp, err, sizeof(err)));
    assert(strstr(err, "no library jars") != NULL);

    // Version-aware classpath: only libraries listed for this version, in JSON
    // order, ignoring other versions' jars in the shared libraries directory.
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
        std::string vclient = vdir + "/client.jar";
        write_file(vclient.c_str(), "x");
        FILE *jf = fopen((vdir + "/version.json").c_str(), "wb");
        assert(jf);
        fprintf(jf,
            "{\"assetIndex\":{\"id\":\"36\",\"url\":\"https://x/36.json\",\"sha1\":\"%s\",\"size\":1},"
            "\"libraries\":["
            "{\"downloads\":{\"artifact\":{\"path\":\"sub/b.jar\",\"url\":\"https://x/b\",\"sha1\":\"%s\",\"size\":1}}},"
            "{\"rules\":[{\"action\":\"allow\",\"os\":{\"name\":\"windows\"}}],\"downloads\":{\"artifact\":{\"path\":\"a/a.jar\",\"url\":\"https://x/a\",\"sha1\":\"%s\",\"size\":1}}},"
            "{\"downloads\":{\"artifact\":{\"path\":\"a/a.jar\",\"url\":\"https://x/a\",\"sha1\":\"%s\",\"size\":1}}}"
            "]}", sha, sha, sha, sha);
        fclose(jf);
        assert(mc_classpath_build_version(vlibs.c_str(), (vdir + "/version.json").c_str(),
                                          vclient.c_str(), &cp, err, sizeof(err)));
        std::string vexpect = vlibs + "/sub/b.jar:" + vlibs + "/a/a.jar:" + vclient;
        assert(cp == vexpect);
        assert(cp.find("old.jar") == std::string::npos);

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
    mc_launch_spec(&acct, "26.4", "36", "/lib/a.jar:/client.jar",
                   "/game", "/assets", "/natives", "/tmp", &spec, false);
    assert(has_opt(spec.jvm_opts, "-Dos.name=FreeBSD"));
    assert(has_opt(spec.jvm_opts, "-Xmx1536M"));
    assert(has_opt(spec.jvm_opts, "-XX:CompressedClassSpaceSize=256m"));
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
    assert(has_opt(spec.jvm_opts, "--enable-native-access=ALL-UNNAMED"));
    assert(has_opt(spec.jvm_opts, "--add-exports=java.base/jdk.internal.misc=ALL-UNNAMED"));
    assert(has_opt(spec.jvm_opts, "-Dminecraft.launcher.brand=tessel"));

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
    // Offline skips the services API fetch that otherwise hangs startup.
    {
        bool has_offline_flag = false;
        for (auto &a : offline_spec.game_args)
            if (a == "--offlineDeveloperMode") has_offline_flag = true;
        assert(has_offline_flag);
        for (auto &a : spec.game_args)
            assert(a != "--offlineDeveloperMode");
    }

    // Optional clientId/xuid are passed when present.
    snprintf(acct.client_id, sizeof(acct.client_id), "cid-9");
    snprintf(acct.xuid, sizeof(acct.xuid), "xuid-7");
    mc_launch_spec(&acct, "26.4", "36", "/cp", "/game", "/assets", "/natives", "/tmp", &spec, false);
    assert(strcmp(arg_val(spec.game_args, "--clientId"), "cid-9") == 0);
    assert(strcmp(arg_val(spec.game_args, "--xuid"), "xuid-7") == 0);

    // Performance options: Fancy visuals preserved, CPU-heavy distances capped,
    // preset switched to custom so Options.load doesn't reset them.
    {
        std::string optpath = std::string(BASE) + "/options.txt";
        write_file(optpath.c_str(),
            "version:5136\n"
            "ao:false\n"
            "graphicsPreset:\"fancy\"\n"
            "renderDistance:16\n"
            "simulationDistance:12\n"
            "prioritizeChunkUpdates:1\n"
            "gamma:0.5\n"
            "key_key.attack:key.mouse.left\n");
        char oerr[128] = "";
        assert(mc_options_apply_perf(optpath.c_str(), oerr, sizeof(oerr)));
        FILE *of = fopen(optpath.c_str(), "rb");
        assert(of);
        char obuf[8192];
        size_t on = fread(obuf, 1, sizeof(obuf) - 1, of);
        fclose(of);
        obuf[on] = '\0';
        std::string text(obuf);
        assert(text.find("version:5136\n") != std::string::npos);
        assert(text.find("graphicsPreset:\"custom\"\n") != std::string::npos);
        assert(text.find("renderDistance:6\n") != std::string::npos);
        assert(text.find("simulationDistance:5\n") != std::string::npos);
        assert(text.find("prioritizeChunkUpdates:0\n") != std::string::npos);
        assert(text.find("inactivityFpsLimit:\"minimized\"\n") != std::string::npos);
        assert(text.find("ao:true\n") != std::string::npos);
        assert(text.find("entityShadows:true\n") != std::string::npos);
        assert(text.find("renderClouds:\"true\"\n") != std::string::npos);
        assert(text.find("mipmapLevels:4\n") != std::string::npos);
        assert(text.find("gamma:0.5\n") != std::string::npos);
        assert(text.find("key_key.attack:key.mouse.left\n") != std::string::npos);
        // Missing options.txt is a no-op (the game creates it on first launch).
        assert(mc_options_apply_perf((std::string(BASE) + "/no-options.txt").c_str(),
                                     oerr, sizeof(oerr)));
        unlink(optpath.c_str());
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
