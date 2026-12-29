#include "overrides.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

static void write_file(const std::string &path, const std::string &data) {
    FILE *f = fopen(path.c_str(), "wb");
    assert(f);
    if (!data.empty()) assert(fwrite(data.data(), 1, data.size(), f) == data.size());
    assert(fclose(f) == 0);
}

static std::string read_file(const std::string &path) {
    FILE *f = fopen(path.c_str(), "rb");
    assert(f);
    std::string out;
    char buf[256];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
    fclose(f);
    return out;
}

static bool has_key(const std::vector<std::string> &keys, const char *want) {
    for (const std::string &k : keys)
        if (k == want) return true;
    return false;
}

int main(void) {
    char root_buf[] = "/tmp/tessel_overrides_test_XXXXXX";
    assert(mkdtemp(root_buf) != NULL);
    std::string root = root_buf;
    std::string env = root + "/runtime_env.cfg";
    std::string extra = root + "/jvm_extra.txt";

    AdvancedOverrides o;
    overrides_scan(root.c_str(), NULL, &o);
    assert(!o.any());
    assert(overrides_summary(o) == "none");
    overrides_scan(NULL, NULL, &o); // uses /data/tessel, should not crash
    overrides_scan(root.c_str(), "   ", &o);
    assert(!o.any());

    // runtime_env.cfg: keys only, comments/malformed lines ignored.
    write_file(env,
               "# debug knobs\n"
               "MESA_DEBUG=1\n"
               "SECRET_TOKEN=supersecret\n"
               "  KEY2 = value2\n"
               "DUP=first\n"
               "DUP=second\n"
               "NO_EQUALS\n"
               "BAD KEY=3\n");
    write_file(extra,
               "--patch-module=jdk.net=/data/tessel/jdkpatch\n"
               "--patch-module=java.base=/data/tessel/jdkpatch/base\n"
               "-XX:MaxGCPauseMillis=99\n"
               "-Dpassword=topsecret\n"
               "# a comment\n"
               "-javaagent:/secret/agent.jar\n"
               "-Xmx1024M\n");
    overrides_scan(root.c_str(), "-XX:+UseSerialGC -Dfoo=bar", &o);
    assert(o.any());
    assert(o.runtime_env && o.jvm_extra && o.profile_jvm);
    assert(has_key(o.runtime_keys, "MESA_DEBUG"));
    assert(has_key(o.runtime_keys, "SECRET_TOKEN"));
    assert(has_key(o.runtime_keys, "KEY2"));
    assert(has_key(o.runtime_keys, "DUP"));
    assert(o.runtime_keys.size() == 4); // deduplicated
    assert(has_key(o.jvm_keys, "-XX:MaxGCPauseMillis"));
    assert(has_key(o.jvm_keys, "-Dpassword"));
    assert(has_key(o.jvm_keys, "-javaagent"));
    assert(has_key(o.jvm_keys, "-Xmx"));
    assert(!has_key(o.jvm_keys, "--patch-module=jdk.net=/data/tessel/jdkpatch"));
    assert(has_key(o.profile_keys, "-XX:+UseSerialGC"));
    assert(has_key(o.profile_keys, "-Dfoo"));
    std::string summary = overrides_summary(o);
    assert(summary.find("runtime_env.cfg=[") != std::string::npos);
    assert(summary.find("MESA_DEBUG") != std::string::npos);
    assert(summary.find("jvm_extra.txt=[") != std::string::npos);
    assert(summary.find("profile JVM=[") != std::string::npos);
    assert(summary.find("supersecret") == std::string::npos);
    assert(summary.find("value2") == std::string::npos);
    assert(summary.find("topsecret") == std::string::npos);
    assert(summary.find("/secret/agent.jar") == std::string::npos);
    assert(summary.find("1024M") == std::string::npos);

    // Only the two required patch-module lines are not an override.
    write_file(extra,
               "  --patch-module=jdk.net=/data/tessel/jdkpatch\r\n"
               "--patch-module=java.base=/data/tessel/jdkpatch/base\n");
    unlink(env.c_str());
    overrides_scan(root.c_str(), "", &o);
    assert(!o.any());

    // A third line beyond the required pair is detected.
    write_file(extra, read_file(extra) + "-Dkeep=1\n");
    overrides_scan(root.c_str(), NULL, &o);
    assert(o.jvm_extra && has_key(o.jvm_keys, "-Dkeep"));
    assert(overrides_summary(o).find("=1") == std::string::npos);

    // Bad file types and oversized files are surfaced explicitly.
    unlink(extra.c_str());
    assert(mkdir(env.c_str(), 0755) == 0);
    overrides_scan(root.c_str(), NULL, &o);
    assert(o.runtime_env && o.runtime_env_error);
    assert(has_key(o.runtime_keys, "(not-regular)"));
    assert(rmdir(env.c_str()) == 0);
    assert(mkdir(extra.c_str(), 0755) == 0);
    overrides_scan(root.c_str(), NULL, &o);
    assert(o.jvm_extra && o.jvm_extra_error);
    assert(has_key(o.jvm_keys, "(not-regular)"));
    assert(rmdir(extra.c_str()) == 0);
    std::string big(300 * 1024, 'x');
    write_file(env, big);
    overrides_scan(root.c_str(), NULL, &o);
    assert(o.runtime_env && o.runtime_env_error);
    assert(has_key(o.runtime_keys, "(too-large)"));
    unlink(env.c_str());

    // Many keys produce an explicit marker instead of a silent overlong line.
    std::string many;
    for (int i = 0; i < 80; i++)
        many += "KEY_" + std::to_string(i) + "=value\n";
    write_file(env, many);
    overrides_scan(root.c_str(), NULL, &o);
    summary = overrides_summary(o);
    assert(summary.size() <= 400);
    assert(summary.find("+more") != std::string::npos);
    assert(summary.find("value") == std::string::npos);
    unlink(env.c_str());

    // Reversible disable action renames only runtime_env.cfg.
    char err[192] = "";
    assert(!overrides_disable_runtime_env(root.c_str(), err, sizeof(err)));
    assert(strstr(err, "not present") != NULL);
    write_file(env, "MESA_DEBUG=1\n");
    write_file(extra, "-Dkeep=1\n");
    std::string disabled = root + "/runtime_env.cfg.disabled";
    write_file(disabled, "OLD=1\n");
    assert(!overrides_disable_runtime_env(root.c_str(), err, sizeof(err)));
    assert(strstr(err, "already exists") != NULL);
    assert(read_file(env) == "MESA_DEBUG=1\n");
    unlink(disabled.c_str());
    assert(overrides_disable_runtime_env(root.c_str(), err, sizeof(err)));
    assert(access(env.c_str(), F_OK) != 0);
    assert(read_file(disabled) == "MESA_DEBUG=1\n");
    assert(read_file(extra) == "-Dkeep=1\n");
    assert(rename(disabled.c_str(), env.c_str()) == 0);
    assert(read_file(env) == "MESA_DEBUG=1\n");
    assert(!overrides_disable_runtime_env(NULL, err, sizeof(err)));
    unlink(env.c_str());
    assert(mkdir(env.c_str(), 0755) == 0);
    assert(!overrides_disable_runtime_env(root.c_str(), err, sizeof(err)));
    assert(strstr(err, "not a regular file") != NULL);
    assert(rmdir(env.c_str()) == 0);
    unlink(extra.c_str());
    assert(rmdir(root.c_str()) == 0);
    std::printf("overrides_test: OK\n");
    return 0;
}
