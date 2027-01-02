#include "runtime_sync.h"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

static void mkdir_p(const char *p) {
    char b[256]; snprintf(b, sizeof(b), "%s", p);
    for (char *q = b + 1; *q; q++) if (*q == '/') { *q = 0; mkdir(b, 0755); *q = '/'; }
    mkdir(b, 0755);
}
static void add_entry_declared(FILE *f, const char *path, const char *data,
                               uint64_t declared_size) {
    uint32_t pl = (uint32_t)strlen(path);
    uint8_t h[12];
    for (int i = 0; i < 4; i++) h[i] = (uint8_t)(pl >> (8 * i));
    for (int i = 0; i < 8; i++) h[4 + i] = (uint8_t)(declared_size >> (8 * i));
    fwrite(h, 1, 12, f); fwrite(path, 1, pl, f);
    if (data) fwrite(data, 1, strlen(data), f);
}
static void add_entry(FILE *f, const char *path, const char *data) {
    add_entry_declared(f, path, data, (uint64_t)strlen(data));
}
static void write_test_bundle(const char *bundle_path, const char *magic,
                              const char *entry_path, const char *data,
                              uint64_t declared_size) {
    FILE *f = fopen(bundle_path, "wb"); assert(f);
    fwrite(magic, 1, 8, f);
    if (entry_path) {
        uint32_t pl = (uint32_t)strlen(entry_path);
        uint8_t h[12];
        for (int i = 0; i < 4; i++) h[i] = (uint8_t)(pl >> (8 * i));
        for (int i = 0; i < 8; i++) h[4 + i] = (uint8_t)(declared_size >> (8 * i));
        fwrite(h, 1, 12, f);
        fwrite(entry_path, 1, pl, f);
        if (data) fwrite(data, 1, strlen(data), f);
    }
    fclose(f);
}
static bool file_is(const char *p, const char *s) {
    FILE *f = fopen(p, "rb"); if (!f) return false;
    char b[512] = {0}; size_t n = fread(b, 1, sizeof(b) - 1, f); fclose(f);
    b[n] = 0; return strcmp(b, s) == 0;
}
static bool file_contains(const char *p, const char *s) {
    FILE *f = fopen(p, "rb"); if (!f) return false;
    char b[1024] = {0}; size_t n = fread(b, 1, sizeof(b) - 1, f); fclose(f);
    b[n] = 0; return strstr(b, s) != NULL;
}

int main(void) {
    const char *root = "/tmp/tessel_runtime_sync_test";
    char cmd[256]; snprintf(cmd, sizeof(cmd), "rm -rf %s", root); assert(system(cmd) == 0);
    char bundle[200], dst[200];
    snprintf(bundle, sizeof(bundle), "%s/runtime.bundle", root);
    snprintf(dst, sizeof(dst), "%s/data", root);
    mkdir_p(root);
    FILE *f = fopen(bundle, "wb"); assert(f);
    fwrite("TESSELB1", 1, 8, f);
    add_entry(f, "jre/25/lib/server/libjvm.prx", "jvm");
    add_entry(f, "jre/25/lib/modules", "mods");
    add_entry(f, "jdkpatch/jdk/net/BsdSocketOptions.class", "patch");
    add_entry(f, "jdkpatch/base/sun/net/dns/ResolverConfigurationImpl.class", "dnspatch");
    add_entry(f, "jdkpatch/base/java/net/MulticastSocket.class", "mcast");
    add_entry(f, "jdkpatch/desktop/sun/font/PlatformFontInfo.class", "desktop");
    fclose(f);
    char err[160] = "";
    assert(runtime_sync_bundle(bundle, dst, "1.06", err, sizeof(err)) == 1);
    char p[300];
    snprintf(p, sizeof(p), "%s/jre/25/lib/server/libjvm.prx", dst); assert(file_is(p, "jvm"));
    snprintf(p, sizeof(p), "%s/jre/25/lib/modules", dst); assert(file_is(p, "mods"));
    snprintf(p, sizeof(p), "%s/jdkpatch/base/java/net/MulticastSocket.class", dst); assert(file_is(p, "mcast"));
    snprintf(p, sizeof(p), "%s/jvm_extra.txt", dst); assert(file_is(p, "--patch-module=jdk.net=/data/tessel/jdkpatch\n--patch-module=java.base=/data/tessel/jdkpatch/base\n"));
    assert(runtime_sync_bundle(bundle, dst, "1.06", err, sizeof(err)) == 0);
    // Missing critical file causes re-extraction.
    snprintf(p, sizeof(p), "%s/jdkpatch/jdk/net/BsdSocketOptions.class", dst); remove(p);
    assert(runtime_sync_bundle(bundle, dst, "1.06", err, sizeof(err)) == 1);
    snprintf(p, sizeof(p), "%s/jdkpatch/base/sun/net/dns/ResolverConfigurationImpl.class", dst); remove(p);
    assert(runtime_sync_bundle(bundle, dst, "1.06", err, sizeof(err)) == 1);
    snprintf(p, sizeof(p), "%s/jdkpatch/base/java/net/MulticastSocket.class", dst); remove(p);
    assert(runtime_sync_bundle(bundle, dst, "1.06", err, sizeof(err)) == 1);
    snprintf(p, sizeof(p), "%s/jdkpatch/desktop/sun/font/PlatformFontInfo.class", dst); remove(p);
    assert(runtime_sync_bundle(bundle, dst, "1.06", err, sizeof(err)) == 1);
    // New version extracts again.
    assert(runtime_sync_bundle(bundle, dst, "1.07", err, sizeof(err)) == 1);

    // Unsafe relative paths are rejected without writing files.
    char malformed[220], bad_dst[220];
    snprintf(malformed, sizeof(malformed), "%s/malformed.bundle", root);
    snprintf(bad_dst, sizeof(bad_dst), "%s/bad_paths", root);
    const char *bad_paths[] = {"../evil", "/abs/evil", "a\\b", "a/./b", "a//b", "."};
    for (size_t i = 0; i < sizeof(bad_paths)/sizeof(bad_paths[0]); i++) {
        write_test_bundle(malformed, "TESSELB1", bad_paths[i], "x", 1);
        assert(runtime_sync_bundle(malformed, bad_dst, "2.00", err, sizeof(err)) == -1);
    }

    // Truncated data is rejected.
    write_test_bundle(malformed, "TESSELB1", "jre/25/lib/modules", "xx", 100);
    snprintf(bad_dst, sizeof(bad_dst), "%s/bad_trunc", root);
    assert(runtime_sync_bundle(malformed, bad_dst, "2.00", err, sizeof(err)) == -1);

    // A bundle that omits required critical files is rejected.
    write_test_bundle(malformed, "TESSELB1", "jre/25/lib/modules", "mods", 4);
    snprintf(bad_dst, sizeof(bad_dst), "%s/bad_missing", root);
    assert(runtime_sync_bundle(malformed, bad_dst, "2.00", err, sizeof(err)) == -1);

    // Entry size and path-length limits are enforced before reading data.
    write_test_bundle(malformed, "TESSELB1", "jre/25/lib/modules", NULL,
                      (uint64_t)512 * 1024 * 1024 + 1);
    snprintf(bad_dst, sizeof(bad_dst), "%s/bad_limits", root);
    assert(runtime_sync_bundle(malformed, bad_dst, "2.00", err, sizeof(err)) == -1);
    char long_path[385];
    memset(long_path, 'a', 384);
    long_path[384] = '\0';
    write_test_bundle(malformed, "TESSELB1", long_path, NULL, 0);
    assert(runtime_sync_bundle(malformed, bad_dst, "2.00", err, sizeof(err)) == -1);

    // Existing jvm_extra.txt is preserved, not overwritten.
    char extra_dst[220], extra_file[300];
    snprintf(extra_dst, sizeof(extra_dst), "%s/extra_dst", root);
    mkdir_p(extra_dst);
    snprintf(extra_file, sizeof(extra_file), "%s/jvm_extra.txt", extra_dst);
    FILE *ef = fopen(extra_file, "wb"); assert(ef);
    fputs("--patch-module=custom\n", ef); fclose(ef);
    assert(runtime_sync_bundle(bundle, extra_dst, "2.01", err, sizeof(err)) == 1);
    assert(file_contains(extra_file, "--patch-module=custom\n"));

    // Edge cases in an isolated temp root.
    char edge_tmpl[] = "/tmp/tessel_runtime_sync_edge_XXXXXX";
    char *edge = mkdtemp(edge_tmpl);
    assert(edge);
    char eb[300], ed[300], badb[300], eerr[160] = "";
    snprintf(eb, sizeof(eb), "%s/good.bundle", edge);
    FILE *gbf = fopen(eb, "wb"); assert(gbf);
    fwrite("TESSELB1", 1, 8, gbf);
    add_entry(gbf, "jre/25/lib/server/libjvm.prx", "jvm");
    add_entry(gbf, "jre/25/lib/modules", "mods");
    add_entry(gbf, "jdkpatch/jdk/net/BsdSocketOptions.class", "patch");
    add_entry(gbf, "jdkpatch/base/sun/net/dns/ResolverConfigurationImpl.class", "dnspatch");
    add_entry(gbf, "jdkpatch/base/java/net/MulticastSocket.class", "mcast");
    add_entry(gbf, "jdkpatch/desktop/sun/font/PlatformFontInfo.class", "desktop");
    fclose(gbf);
    snprintf(badb, sizeof(badb), "%s/bad.bundle", edge);

    // Truncated 1-11 byte headers and trailing garbage are rejected.
    snprintf(ed, sizeof(ed), "%s/trunc_dst", edge);
    for (int n = 1; n <= 11; n++) {
        FILE *tf = fopen(badb, "wb"); assert(tf);
        fwrite("TESSELB1", 1, 8, tf);
        for (int i = 0; i < n; i++) fputc(0, tf);
        fclose(tf);
        assert(runtime_sync_bundle(badb, ed, "3.00", eerr, sizeof(eerr)) == -1);
    }
    for (int n = 1; n <= 11; n++) {
        FILE *tf = fopen(badb, "wb"); assert(tf);
        fwrite("TESSELB1", 1, 8, tf);
        add_entry(tf, "jre/25/lib/server/libjvm.prx", "jvm");
        add_entry(tf, "jre/25/lib/modules", "mods");
        add_entry(tf, "jdkpatch/jdk/net/BsdSocketOptions.class", "patch");
        add_entry(tf, "jdkpatch/base/sun/net/dns/ResolverConfigurationImpl.class", "dnspatch");
        add_entry(tf, "jdkpatch/base/java/net/MulticastSocket.class", "mcast");
        add_entry(tf, "jdkpatch/desktop/sun/font/PlatformFontInfo.class", "desktop");
        for (int i = 0; i < n; i++) fputc('X', tf);
        fclose(tf);
        snprintf(ed, sizeof(ed), "%s/trail_%d", edge, n);
        assert(runtime_sync_bundle(badb, ed, "3.00", eerr, sizeof(eerr)) == -1);
    }

    // Bundle missing any critical entry fails even with stale files and
    // never advances the version stamp.
    const char *crit[6] = {
        "jre/25/lib/server/libjvm.prx",
        "jre/25/lib/modules",
        "jdkpatch/jdk/net/BsdSocketOptions.class",
        "jdkpatch/base/sun/net/dns/ResolverConfigurationImpl.class",
        "jdkpatch/base/java/net/MulticastSocket.class",
        "jdkpatch/desktop/sun/font/PlatformFontInfo.class",
    };
    const char *old_data[6] = {"jvm", "mods", "patch", "dnspatch", "mcast", "desktop"};
    for (int skip = 0; skip < 6; skip++) {
        char sd[300], stampf[340], cf[380];
        snprintf(sd, sizeof(sd), "%s/stale_%d", edge, skip);
        assert(runtime_sync_bundle(eb, sd, "1.00", eerr, sizeof(eerr)) == 1);
        FILE *mf = fopen(badb, "wb"); assert(mf);
        fwrite("TESSELB1", 1, 8, mf);
        for (int i = 0; i < 6; i++)
            if (i != skip) add_entry(mf, crit[i], "NEW");
        fclose(mf);
        assert(runtime_sync_bundle(badb, sd, "1.01", eerr, sizeof(eerr)) == -1);
        snprintf(stampf, sizeof(stampf), "%s/.tessel_runtime_version", sd);
        assert(file_is(stampf, "1.00\n"));
        snprintf(cf, sizeof(cf), "%s/%s", sd, crit[skip]);
        assert(file_is(cf, old_data[skip]));
    }

    // Zero-byte critical file is treated as missing and re-extracted.
    {
        char zd[300], zf[340];
        snprintf(zd, sizeof(zd), "%s/zero_dst", edge);
        assert(runtime_sync_bundle(eb, zd, "1.00", eerr, sizeof(eerr)) == 1);
        snprintf(zf, sizeof(zf), "%s/jre/25/lib/modules", zd);
        FILE *zfh = fopen(zf, "wb"); assert(zfh); fclose(zfh);
        assert(runtime_sync_bundle(eb, zd, "1.00", eerr, sizeof(eerr)) == 1);
        assert(file_is(zf, "mods"));
    }

    // Failed extraction preserves the previous destination file, leaves no
    // .tmp file, and keeps the old stamp.
    {
        char gb[300], fdst[300], target[360], ttmp[380], stampf[340];
        snprintf(gb, sizeof(gb), "%s/good_extra.bundle", edge);
        FILE *gf = fopen(gb, "wb"); assert(gf);
        fwrite("TESSELB1", 1, 8, gf);
        add_entry(gf, crit[0], "jvm");
        add_entry(gf, crit[1], "mods");
        add_entry(gf, crit[2], "patch");
        add_entry(gf, crit[3], "dnspatch");
        add_entry(gf, crit[4], "mcast");
        add_entry(gf, crit[5], "desktop");
        add_entry(gf, "jre/25/lib/data.bin", "OLD");
        fclose(gf);
        snprintf(fdst, sizeof(fdst), "%s/fail_dst", edge);
        assert(runtime_sync_bundle(gb, fdst, "1.00", eerr, sizeof(eerr)) == 1);
        snprintf(target, sizeof(target), "%s/jre/25/lib/data.bin", fdst);
        snprintf(ttmp, sizeof(ttmp), "%s.tmp", target);
        assert(file_is(target, "OLD"));
        FILE *ff = fopen(badb, "wb"); assert(ff);
        fwrite("TESSELB1", 1, 8, ff);
        add_entry(ff, crit[0], "NEW");
        add_entry(ff, crit[1], "NEW");
        add_entry(ff, crit[2], "NEW");
        add_entry(ff, crit[3], "NEW");
        add_entry(ff, crit[4], "NEW");
        add_entry(ff, crit[5], "NEW");
        add_entry_declared(ff, "jre/25/lib/data.bin", "TOO_SHORT", 100);
        fclose(ff);
        assert(runtime_sync_bundle(badb, fdst, "1.01", eerr, sizeof(eerr)) == -1);
        assert(file_is(target, "OLD"));
        struct stat sttmp;
        assert(stat(ttmp, &sttmp) != 0);
        snprintf(stampf, sizeof(stampf), "%s/.tessel_runtime_version", fdst);
        assert(file_is(stampf, "1.00\n"));

        // tmp/jna/lwjgl/netty directories are created.
        const char *tdirs[] = {"tmp", "tmp/jna", "tmp/lwjgl", "tmp/netty"};
        for (size_t i = 0; i < sizeof(tdirs)/sizeof(tdirs[0]); i++) {
            char tp[360];
            snprintf(tp, sizeof(tp), "%s/%s", fdst, tdirs[i]);
            struct stat tst;
            assert(stat(tp, &tst) == 0 && S_ISDIR(tst.st_mode));
            assert((tst.st_mode & 0777) == 0700);
        }
    }

    // jvm_extra.txt empty/malformed is repaired preserving extra lines;
    // a valid file is left untouched.
    {
        char dirs[4][300];
        for (int i = 0; i < 4; i++) {
            snprintf(dirs[i], sizeof(dirs[i]), "%s/extra_case_%d", edge, i);
            mkdir_p(dirs[i]);
        }
        char jf[340];
        snprintf(jf, sizeof(jf), "%s/jvm_extra.txt", dirs[0]); // missing
        assert(runtime_sync_bundle(eb, dirs[0], "1.00", eerr, sizeof(eerr)) == 1);
        assert(file_is(jf, "--patch-module=jdk.net=/data/tessel/jdkpatch\n--patch-module=java.base=/data/tessel/jdkpatch/base\n"));

        snprintf(jf, sizeof(jf), "%s/jvm_extra.txt", dirs[1]); // empty
        FILE *x = fopen(jf, "wb"); assert(x); fclose(x);
        assert(runtime_sync_bundle(eb, dirs[1], "1.00", eerr, sizeof(eerr)) == 1);
        assert(file_is(jf, "--patch-module=jdk.net=/data/tessel/jdkpatch\n--patch-module=java.base=/data/tessel/jdkpatch/base\n"));

        snprintf(jf, sizeof(jf), "%s/jvm_extra.txt", dirs[2]); // malformed
        x = fopen(jf, "wb"); assert(x);
        fputs("--patch-module=jdk.net=/wrong\n--patch-module=java.base=/wrong\n-Xmx1g\n", x);
        fclose(x);
        assert(runtime_sync_bundle(eb, dirs[2], "1.00", eerr, sizeof(eerr)) == 1);
        assert(file_contains(jf, "-Xmx1g\n"));
        assert(file_contains(jf, "--patch-module=jdk.net=/data/tessel/jdkpatch\n"));
        assert(file_contains(jf, "--patch-module=java.base=/data/tessel/jdkpatch/base\n"));
        assert(!file_contains(jf, "/wrong"));

        snprintf(jf, sizeof(jf), "%s/jvm_extra.txt", dirs[3]); // valid
        x = fopen(jf, "wb"); assert(x);
        fputs("--patch-module=jdk.net=/data/tessel/jdkpatch\n--patch-module=java.base=/data/tessel/jdkpatch/base\n-Xmx2g\n", x);
        fclose(x);
        assert(runtime_sync_bundle(eb, dirs[3], "1.00", eerr, sizeof(eerr)) == 1);
        assert(file_is(jf, "--patch-module=jdk.net=/data/tessel/jdkpatch\n--patch-module=java.base=/data/tessel/jdkpatch/base\n-Xmx2g\n"));
    }

    // Executable mode for .prx/.so/so.N/bin/jspawnhelper, 0644 for data.
    {
        char pb[300], pd[300];
        snprintf(pb, sizeof(pb), "%s/perm.bundle", edge);
        FILE *pf = fopen(pb, "wb"); assert(pf);
        fwrite("TESSELB1", 1, 8, pf);
        add_entry(pf, crit[0], "jvm");
        add_entry(pf, crit[1], "mods");
        add_entry(pf, crit[2], "patch");
        add_entry(pf, crit[3], "dnspatch");
        add_entry(pf, crit[4], "mcast");
        add_entry(pf, crit[5], "desktop");
        add_entry(pf, "jre/25/lib/extra.so", "so");
        add_entry(pf, "jre/25/lib/extra.so.1", "so1");
        add_entry(pf, "jre/25/bin/java", "java");
        add_entry(pf, "jre/25/jspawnhelper", "spawn");
        add_entry(pf, "jre/25/lib/data.txt", "data");
        fclose(pf);
        snprintf(pd, sizeof(pd), "%s/perm_dst", edge);
        assert(runtime_sync_bundle(pb, pd, "1.00", eerr, sizeof(eerr)) == 1);
        const char *exec_files[] = {
            "jre/25/lib/server/libjvm.prx", "jre/25/lib/extra.so",
            "jre/25/lib/extra.so.1", "jre/25/bin/java", "jre/25/jspawnhelper",
        };
        for (size_t i = 0; i < sizeof(exec_files)/sizeof(exec_files[0]); i++) {
            char fp[380]; struct stat st;
            snprintf(fp, sizeof(fp), "%s/%s", pd, exec_files[i]);
            assert(stat(fp, &st) == 0 && (st.st_mode & 0777) == 0755);
        }
        const char *data_files[] = {
            "jre/25/lib/modules", "jdkpatch/jdk/net/BsdSocketOptions.class",
            "jdkpatch/base/sun/net/dns/ResolverConfigurationImpl.class",
            "jdkpatch/base/java/net/MulticastSocket.class",
            "jdkpatch/desktop/sun/font/PlatformFontInfo.class",
            "jre/25/lib/data.txt",
        };
        for (size_t i = 0; i < sizeof(data_files)/sizeof(data_files[0]); i++) {
            char fp[380]; struct stat st;
            snprintf(fp, sizeof(fp), "%s/%s", pd, data_files[i]);
            assert(stat(fp, &st) == 0 && (st.st_mode & 0777) == 0644);
        }
    }

    char clean_cmd[320];
    snprintf(clean_cmd, sizeof(clean_cmd), "rm -rf %s", edge);
    assert(system(clean_cmd) == 0);

    // DNS config writer: primary/secondary ordering, deduplication, invalid
    // tokens ignored, and stale file removal when no valid server remains.
    {
        char dpath[320], derr[128] = "";
        snprintf(dpath, sizeof(dpath), "%s/dns.conf", root);
        assert(runtime_sync_write_dns_config(dpath, "62.210.38.117", "8.8.8.8", derr, sizeof(derr)));
        assert(file_is(dpath, "nameserver 62.210.38.117\nnameserver 8.8.8.8\n"));
        assert(runtime_sync_write_dns_config(dpath, "62.210.38.117", "62.210.38.117", derr, sizeof(derr)));
        assert(file_is(dpath, "nameserver 62.210.38.117\n"));
        assert(runtime_sync_write_dns_config(dpath, "bad name\n", "1.1.1.1", derr, sizeof(derr)));
        assert(file_is(dpath, "nameserver 1.1.1.1\n"));
        assert(runtime_sync_write_dns_config(dpath, "0.0.0.0", "::", derr, sizeof(derr)));
        struct stat dstat;
        assert(stat(dpath, &dstat) != 0);
        assert(runtime_sync_write_dns_config(dpath, "", "", derr, sizeof(derr)));
        assert(stat(dpath, &dstat) != 0);
    }

    // Bad magic and missing inputs rejected.
    FILE *bad = fopen(bundle, "wb"); assert(bad); fwrite("BADMAGIC", 1, 8, bad); fclose(bad);
    assert(runtime_sync_bundle(bundle, dst, "1.09", err, sizeof(err)) == -1);
    assert(runtime_sync_bundle(NULL, dst, "1.09", err, sizeof(err)) == -1);
    assert(runtime_sync_bundle(bundle, NULL, "1.09", err, sizeof(err)) == -1);
    assert(runtime_sync_bundle(bundle, dst, "", err, sizeof(err)) == -1);
    printf("runtime_sync_test OK\n");
    return 0;
}
