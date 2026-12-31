#include "crash_report.h"

#include <cassert>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

static void mkdir_p(const char *p) {
    char buf[512];
    int n = snprintf(buf, sizeof(buf), "%s", p);
    assert(n > 0 && (size_t)n < sizeof(buf));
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
    char dir[512];
    int n = snprintf(dir, sizeof(dir), "%s", path);
    assert(n > 0 && (size_t)n < sizeof(dir));
    char *slash = strrchr(dir, '/');
    assert(slash != NULL);
    *slash = '\0';
    mkdir_p(dir);
    FILE *f = fopen(path, "wb");
    assert(f != NULL);
    size_t len = strlen(data);
    if (len > 0) assert(fwrite(data, 1, len, f) == len);
    assert(fclose(f) == 0);
}

static bool contains(const char *hay, const char *needle) {
    return hay && needle && strstr(hay, needle) != NULL;
}

static bool view_contains(const CrashReportView &v, const char *needle) {
    for (int i = 0; i < v.line_count; i++)
        if (contains(v.lines[i].text, needle)) return true;
    return false;
}

static void test_paths(void) {
    assert(crash_game_dir_valid("/data/tessel/game"));
    assert(crash_game_dir_valid("/data/tessel/games/My_Profile-2.0"));
    assert(!crash_game_dir_valid(NULL));
    assert(!crash_game_dir_valid(""));
    assert(!crash_game_dir_valid("/data/tessel/game/"));
    assert(!crash_game_dir_valid("/data/tessel/games/"));
    assert(!crash_game_dir_valid("/data/tessel/games/../escape"));
    assert(!crash_game_dir_valid("/data/tessel/games/a/b"));
    assert(!crash_game_dir_valid("/data/tessel/games/.hidden"));
    assert(!crash_game_dir_valid("/data/tessel/games/bad name"));
    assert(!crash_game_dir_valid("/data/tessel/games/bad\nname"));
    assert(!crash_game_dir_valid("/data/other/game"));

    assert(crash_safe_game_dir("/tmp/tessel_crash_game"));
    assert(crash_safe_game_dir("/data/tessel/game"));
    assert(!crash_safe_game_dir(NULL));
    assert(!crash_safe_game_dir(""));
    assert(!crash_safe_game_dir("relative/game"));
    assert(!crash_safe_game_dir("/tmp/../escape"));
    assert(!crash_safe_game_dir("/tmp/./x"));
    assert(!crash_safe_game_dir("/tmp//x"));
    assert(!crash_safe_game_dir("/tmp/bad\nname"));

    char p[CRASH_PATH_MAX];
    assert(crash_latest_log_path("/data/tessel/game", p, sizeof(p)));
    assert(strcmp(p, "/data/tessel/game/logs/latest.log") == 0);
    assert(!crash_latest_log_path("/tmp/x", p, 8));
    assert(!crash_latest_log_path("../x", p, sizeof(p)));

    assert(crash_valid_report_name("crash-2025-02-03_11.22.33-client.txt"));
    assert(crash_valid_report_name("Crash.TXT"));
    assert(!crash_valid_report_name(NULL));
    assert(!crash_valid_report_name(""));
    assert(!crash_valid_report_name(".hidden.txt"));
    assert(!crash_valid_report_name("notes.log"));
    assert(!crash_valid_report_name("crash-2025.txt.bak"));
    assert(!crash_valid_report_name("../crash.txt"));
    assert(!crash_valid_report_name("sub/crash.txt"));
    assert(!crash_valid_report_name("bad\\crash.txt"));
    assert(!crash_valid_report_name("bad\ncrash.txt"));
    char longname[CRASH_NAME_MAX + 8];
    memset(longname, 'a', sizeof(longname));
    memcpy(longname + sizeof(longname) - 5, ".txt", 5);
    assert(!crash_valid_report_name(longname));
}

static void test_redaction(void) {
    const char *literals[] = {"SecretPlayer", "0123456789abcdef0123456789abcdef",
                              "profile-id-xyz"};
    const char *lines[] = {
        "[12:00:00] [Render thread/INFO]: Setting user: SecretPlayer",
        "args: --accessToken eyJhbGciOiJIUzI1NiJ9.eyJzdWIiOiIxMjM0In0.sig1234567890 "
        "--username SecretPlayer --uuid 0123456789abcdef0123456789abcdef "
        "--xuid 123456789 --clientId client-abc --email user@example.com",
        "GET /x?access_token=abc123&refresh_token=def456&code=DEVICECODE HTTP/1.1",
        "Authorization: Bearer supersecrettoken",
        "\"refreshToken\":\"opaque_refresh_token_value\"",
        "{\"client_secret\": \"clientsecret\"} profile_name=SecretPlayer profile-id-xyz",
        "standalone eyJxd2VydHl1aW9wYXNkZmdoamts.eyJzdWIiOiIxMjM0In0.MTIzNDU2Nzg5MA here",
        "   \x1b[31mjava.lang.NullPointerException: boom\x1b[0m\tframe",
    };
    char out[2048];
    out[0] = '\0';
    for (size_t li = 0; li < sizeof(lines) / sizeof(lines[0]); li++) {
        char one[1024];
        assert(crash_redact_line(lines[li], literals, 3, one, sizeof(one)));
        assert(strchr(one, '\x1b') == NULL);
        assert(strchr(one, '\t') == NULL);
        assert(strchr(one, '\n') == NULL);
        assert(strchr(one, '\r') == NULL);
        if (out[0]) strncat(out, " | ", sizeof(out) - strlen(out) - 1);
        strncat(out, one, sizeof(out) - strlen(out) - 1);
    }
    const char *bad[] = {
        "SecretPlayer", "eyJhbGciOiJIUzI1NiJ9", "sig1234567890",
        "0123456789abcdef0123456789abcdef", "123456789", "client-abc",
        "user@example.com", "abc123", "def456", "DEVICECODE",
        "supersecrettoken", "opaque_refresh_token_value", "clientsecret",
        "profile-id-xyz", "eyJxd2VydHl1aW9wYXNkZmdoamts",
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        if (contains(out, bad[i])) {
            std::fprintf(stderr, "leaked %s in:\n%s\n", bad[i], out);
            assert(false);
        }
    }
    assert(contains(out, "<redacted>"));
    assert(contains(out, "java.lang.NullPointerException: boom"));
    assert(contains(out, "Setting user: <redacted>"));

    // Literal redaction must respect token boundaries and min length.
    const char *lit2[] = {"ab", "Bob"};
    char small[256];
    assert(crash_redact_line("ab Bobobby Bob abc-Bob", lit2, 2, small,
                             sizeof(small)));
    assert(strcmp(small, "ab Bobobby <redacted> abc-<redacted>") == 0);

    // Output cap is respected and never exposes a skipped token prefix.
    char tiny[12];
    assert(crash_redact_line("accessToken=supersecretvalue", NULL, 0, tiny,
                             sizeof(tiny)));
    assert(strlen(tiny) < sizeof(tiny));
    assert(!contains(tiny, "supersecret"));
    assert(crash_redact_line("plain text", NULL, 0, tiny, sizeof(tiny)));
    assert(strcmp(tiny, "plain text") == 0);
    assert(!crash_redact_line(NULL, NULL, 0, tiny, sizeof(tiny)));
    assert(!crash_redact_line("x", NULL, 0, NULL, 0));
}

static void test_newest_report(const char *root) {
    char game[512], dir[600], p[700];
    snprintf(game, sizeof(game), "%s/newest_game", root);
    snprintf(dir, sizeof(dir), "%s/crash-reports", game);
    mkdir_p(dir);
    snprintf(p, sizeof(p), "%s/crash-2024-01-01_10.00.00-client.txt", dir);
    write_file(p, "old");
    snprintf(p, sizeof(p), "%s/crash-2025-02-03_11.22.33-client.txt", dir);
    write_file(p, "new");
    snprintf(p, sizeof(p), "%s/notes.txt", dir);
    write_file(p, "not a crash report? still safe .txt");
    snprintf(p, sizeof(p), "%s/.hidden.txt", dir);
    write_file(p, "hidden");
    snprintf(p, sizeof(p), "%s/notes.log", dir);
    write_file(p, "ignored");
    snprintf(p, sizeof(p), "%s/dir.txt", dir);
    mkdir_p(p);
    snprintf(p, sizeof(p), "%s/link.txt", dir);
    assert(symlink("crash-2025-02-03_11.22.33-client.txt", p) == 0);

    char name[CRASH_NAME_MAX];
    int count = -1;
    assert(crash_newest_report(game, name, sizeof(name), &count));
    assert(strcmp(name, "notes.txt") == 0);
    assert(count == 3);
    // Without the unrelated notes file, timestamped order picks newest.
    char notes[700];
    snprintf(notes, sizeof(notes), "%s/notes.txt", dir);
    assert(remove(notes) == 0);
    assert(crash_newest_report(game, name, sizeof(name), &count));
    assert(strcmp(name, "crash-2025-02-03_11.22.33-client.txt") == 0);
    assert(count == 2);
    assert(crash_newest_report("/tmp/tessel_crash_no_such_dir", name,
                               sizeof(name), &count) == false);
    assert(count == 0);
    assert(name[0] == '\0');
}

static void test_load_latest_and_crash(const char *root) {
    char game[512], logdir[600], crdir[600], p[800];
    snprintf(game, sizeof(game), "%s/game", root);
    snprintf(logdir, sizeof(logdir), "%s/logs", game);
    snprintf(crdir, sizeof(crdir), "%s/crash-reports", game);
    mkdir_p(logdir);
    mkdir_p(crdir);
    snprintf(p, sizeof(p), "%s/latest.log", logdir);
    write_file(p,
        "[12:00:00] [Render thread/INFO]: Starting Minecraft\n"
        "[12:00:01] [Render thread/ERROR]: Something failed\n"
        "java.lang.IllegalStateException: boom at SecretPlayer\n"
        "Caused by: java.io.IOException: disk full\n"
        "    at net.minecraft.Foo.bar(Foo.java:10)\n"
        "    at java.base/java.lang.Thread.run(Thread.java:1)\n"
        "[12:00:02] [Render thread/INFO]: Stopping!\n");

    const char *literals[] = {"SecretPlayer"};
    CrashReportView v;
    assert(crash_report_load(game, "Default", "26.4.1", NULL, NULL,
                             literals, 1, &v));
    assert(v.launch_failed == 0);
    assert(v.has_crash_evidence == 1);
    assert(strstr(v.latest_log_path, "/game/logs/latest.log") != NULL);
    assert(v.line_count > 0);
    assert(view_contains(v, "IllegalStateException: boom"));
    assert(view_contains(v, "IOException: disk full"));
    assert(view_contains(v, "net.minecraft.Foo.bar"));
    assert(!view_contains(v, "SecretPlayer"));
    assert(!view_contains(v, "Stopping!"));
    assert(v.latest_summary[0] != '\0');

    // Crash report is extracted and Description drives the summary.
    snprintf(p, sizeof(p), "%s/crash-2025-02-03_11.22.33-client.txt", crdir);
    write_file(p,
        "---- Minecraft Crash Report ----\n"
        "// Ooh. Shiny.\n"
        "\n"
        "Time: 2025-02-03 11:22:33\n"
        "Description: Rendering overlay\n"
        "\n"
        "java.lang.NullPointerException: Cannot invoke \"String.length()\"\n"
        "\targs: --accessToken super_secret_token --username SecretPlayer\n"
        "\tat net.minecraft.client.gui.Gui.render(Gui.java:123)\n"
        "Caused by: java.lang.IllegalArgumentException: bad\n"
        "\tat net.minecraft.Foo.(Foo.java:1)\n");
    assert(crash_report_load(game, "Default", "26.4.1", "JNI_CreateJavaVM failed 1",
                             "crash-2025-02-03_11.22.33-client.txt", literals, 1,
                             &v));
    assert(v.launch_failed == 1);
    assert(strcmp(v.launch_error, "JNI_CreateJavaVM failed 1") == 0);
    // Same crash report as the pre-launch snapshot + latest log has evidence.
    assert(v.has_crash_evidence == 1);
    assert(strcmp(v.crash_report_name,
                  "crash-2025-02-03_11.22.33-client.txt") == 0);
    assert(strstr(v.crash_report_path, "/game/crash-reports/") != NULL);
    assert(contains(v.crash_summary, "Description: Rendering overlay"));
    assert(view_contains(v, "NullPointerException"));
    assert(view_contains(v, "net.minecraft.client.gui.Gui.render"));
    assert(view_contains(v, "JNI_CreateJavaVM failed 1"));
    assert(!view_contains(v, "super_secret_token"));
    assert(!view_contains(v, "SecretPlayer"));

    // A crash-report-only session with normal latest.log and matching snapshot
    // has no new-crash evidence.
    write_file(p, "[12:00:00] [Render thread/INFO]: normal log\nStopping!\n");
    snprintf(p, sizeof(p), "%s/latest.log", logdir);
    write_file(p, "[12:00:00] [Render thread/INFO]: normal log\nStopping!\n");
    assert(crash_report_load(game, "Default", "26.4.1", NULL,
                             "crash-2025-02-03_11.22.33-client.txt", literals, 1,
                             &v));
    assert(v.has_crash_evidence == 0);
    // Different snapshot marks it as new evidence.
    assert(crash_report_load(game, "Default", "26.4.1", NULL,
                             "crash-2024-01-01_10.00.00-client.txt", literals, 1,
                             &v));
    assert(v.has_crash_evidence == 1);
    // No snapshot at all counts existing crash report as evidence.
    assert(crash_report_load(game, "Default", "26.4.1", NULL, NULL, literals, 1,
                             &v));
    assert(v.has_crash_evidence == 1);

    // Missing logs/reports with explicit failure still produces a usable view.
    char empty[512];
    snprintf(empty, sizeof(empty), "%s/empty_game", root);
    mkdir_p(empty);
    assert(crash_report_load(empty, "Empty", "26.4.1",
                             "offline profile not loaded", NULL, literals, 1,
                             &v));
    assert(v.launch_failed == 1);
    assert(v.has_crash_evidence == 0);
    assert(view_contains(v, "offline profile not loaded"));
    assert(view_contains(v, "No logs/latest.log found"));

    assert(crash_report_load(empty, "Empty", "26.4.1", NULL, NULL, literals, 1,
                             &v));
    assert(v.launch_failed == 0);
    assert(v.line_count > 0);

    // Invalid game dir does not read through traversal and still shows error.
    assert(crash_report_load("/tmp/../etc", "Bad", "26.4.1", "bad path",
                             NULL, literals, 1, &v));
    assert(v.launch_failed == 1);
    assert(view_contains(v, "Invalid game folder path"));
    assert(view_contains(v, "bad path"));
}

static void test_latest_tail_and_truncation(const char *root) {
    char game[512], logdir[600], p[800];
    snprintf(game, sizeof(game), "%s/tail_game", root);
    snprintf(logdir, sizeof(logdir), "%s/logs", game);
    mkdir_p(logdir);
    snprintf(p, sizeof(p), "%s/latest.log", logdir);
    FILE *f = fopen(p, "wb");
    assert(f);
    char filler[1024];
    memset(filler, 'x', sizeof(filler) - 1);
    filler[sizeof(filler) - 1] = '\n';
    for (int i = 0; i < 320; i++)  // > 256 KiB
        assert(fwrite(filler, 1, sizeof(filler), f) == sizeof(filler));
    fputs("java.lang.OutOfMemoryError: Java heap space\n", f);
    fputs("    at net.minecraft.Tail.frame(Tail.java:1)\n", f);
    fclose(f);
    CrashReportView v;
    assert(crash_report_load(game, "Tail", "26.4.1", NULL, NULL, NULL, 0, &v));
    assert(v.has_crash_evidence == 1);
    assert(view_contains(v, "OutOfMemoryError: Java heap space"));
    assert(view_contains(v, "net.minecraft.Tail.frame"));

    // Line cap and truncation marker.
    char crdir[600];
    snprintf(crdir, sizeof(crdir), "%s/crash-reports", game);
    mkdir_p(crdir);
    snprintf(p, sizeof(p), "%s/crash-2030-01-01_00.00.00-client.txt", crdir);
    f = fopen(p, "wb");
    assert(f);
    fputs("---- Minecraft Crash Report ----\nDescription: Too many lines\n", f);
    for (int i = 0; i < 400; i++)
        fprintf(f, "java.lang.RuntimeException: line %d with some padding text\n", i);
    fclose(f);
    remove(logdir);  // avoid latest log evidence here
    rmdir(logdir);
    assert(crash_report_load(game, "Tail", "26.4.1", NULL, NULL, NULL, 0, &v));
    assert(v.line_count == CRASH_MAX_LINES);
    assert(v.truncated == 1);
    assert(v.lines[v.line_count - 1].kind == CRASH_LINE_TRUNCATED);

    // Long-line wrapping remains bounded.
    char wrapgame[512], wrapdir[600];
    snprintf(wrapgame, sizeof(wrapgame), "%s/wrap_game", root);
    snprintf(wrapdir, sizeof(wrapdir), "%s/crash-reports", wrapgame);
    mkdir_p(wrapdir);
    snprintf(p, sizeof(p), "%s/crash-2030-02-02_00.00.00-client.txt", wrapdir);
    f = fopen(p, "wb");
    assert(f);
    fputs("---- Minecraft Crash Report ----\nDescription: ", f);
    for (int i = 0; i < 160; i++) fputc('A' + (i % 26), f);
    fputs("\njava.lang.IllegalStateException: wrap test\n", f);
    fclose(f);
    assert(crash_report_load(wrapgame, "Wrap", "26.4.1", NULL, NULL, NULL, 0, &v));
    bool saw_wrap = false;
    for (int i = 0; i < v.line_count; i++) {
        assert(strlen(v.lines[i].text) < CRASH_LINE_MAX);
        if (contains(v.lines[i].text, "Description:")) saw_wrap = true;
    }
    assert(saw_wrap);
    assert(v.line_count >= 3);
    assert(crash_has_latest_crash_signature("/tmp/tessel_crash_no_such_dir") == false);
}

static void test_benign_log_noise(const char *root) {
    char game[512], logdir[600], crdir[600], p[800];
    snprintf(game, sizeof(game), "%s/noise_game", root);
    snprintf(logdir, sizeof(logdir), "%s/logs", game);
    snprintf(crdir, sizeof(crdir), "%s/crash-reports", game);
    mkdir_p(logdir);
    snprintf(p, sizeof(p), "%s/latest.log", logdir);
    write_file(p,
        "[21:49:20] [Render thread/INFO]: Environment: name='PROD'\n"
        "[21:49:24] [Render thread/INFO]: Setting user: TestPlayer\n"
        "[21:49:24] [Render thread/INFO]: [STDERR]: [LWJGL] [ERROR] "
        "Incompatible Java and native library versions detected.\n"
        "Possible reasons:\n"
        "[21:49:27] [Render thread/INFO]: [STDERR]: [LWJGL] [ThreadLocalUtil] "
        "Unsupported JNI version detected, this may result in a crash. Please "
        "inform LWJGL developers.\n"
        "[21:49:32] [Realms Notification Availability checker #1/INFO]: "
        "Could not authorize you against Realms server: "
        "java.lang.RuntimeException: Failed to parse into SignedJWT: 0\n"
        "[21:49:56] [Render thread/INFO]: Sound engine started\n"
        "[21:51:01] [Render thread/INFO]: Stopping!\n");

    CrashReportView v;
    // The known 1.16.5 LWJGL 3.2.2 warnings and Realms INFO failure are not
    // crash evidence and are filtered out of the viewer's log excerpts.
    assert(!crash_has_latest_crash_signature(game));
    assert(crash_report_load(game, "1.16.5", "1.16.5", NULL, NULL, NULL, 0,
                             &v));
    assert(v.has_crash_evidence == 0);
    assert(!view_contains(v, "Incompatible Java"));
    assert(!view_contains(v, "Unsupported JNI"));
    assert(!view_contains(v, "Could not authorize you"));
    assert(!view_contains(v, "SignedJWT"));

    // A pre-existing crash report whose filename matches the pre-launch
    // snapshot is not new evidence either.
    mkdir_p(crdir);
    snprintf(p, sizeof(p), "%s/crash-2026-12-20_16.24.08-client.txt", crdir);
    write_file(p,
        "---- Minecraft Crash Report ----\n"
        "Description: Initializing game\n"
        "java.lang.UnsatisfiedLinkError: old failure\n");
    assert(crash_report_load(game, "1.16.5", "1.16.5", NULL,
                             "crash-2026-12-20_16.24.08-client.txt", NULL, 0,
                             &v));
    assert(v.has_crash_evidence == 0);
    assert(!view_contains(v, "Incompatible Java"));
    assert(!view_contains(v, "Could not authorize you"));

    // Handled multiline warnings from 1.20.1 (JNA/OSHI hardware info, offline
    // auth 401, FreeBSD narrator) are benign blocks and must not trigger a
    // false crash page after a shutdown-hook relaunch.
    snprintf(p, sizeof(p), "%s/latest.log", logdir);
    write_file(p,
        "[23:53:05] [main/WARN]: Failed retrieving info for group processor\n"
        "java.lang.Error: \n"
        "There is an incompatible JNA native library installed on this system\n"
        "\tat com.sun.jna.Native.<clinit>(Native.java:230)\n"
        "Caused by: java.lang.ExceptionInInitializerError: boom\n"
        "[23:53:05] [main/WARN]: Failed retrieving info for group virtual memory\n"
        "java.lang.NoClassDefFoundError: Could not initialize class com.sun.jna.Native\n"
        "[00:05:04] [main/WARN]: Failed retrieving storage space for jna.tmpdir\n"
        "java.io.IOException: Mount point not found in fstab\n"
        "\tat oshi.hardware.platform.unix.FreeBsdGlobalMemory.queryPhysMem(SourceFile:61)\n"
        "[23:53:26] [Render thread/ERROR]: Failed to verify authentication\n"
        "com.mojang.authlib.exceptions.InvalidCredentialsException: Status: 401\n"
        "[00:05:29] [Download-2/ERROR]: Failed to fetch user properties\n"
        "com.mojang.authlib.exceptions.InvalidCredentialsException: Status: 401\n"
        "\tat com.mojang.authlib.yggdrasil.YggdrasilUserApiService.fetchProperties(SourceFile:150)\n"
        "[00:05:53] [IO-Worker-1/ERROR]: Couldn't connect to realms\n"
        "ese: Realms authentication error with message 'Failed to parse into SignedJWT: 0'\n"
        "\tat com.mojang.authlib.yggdrasil.YggdrasilUserApiService.<init>(SourceFile:55)\n"
        "Caused by: com.mojang.authlib.minecraft.MinecraftClientHttpException: Status: 401\n"
        "[23:53:28] [Render thread/INFO]: [STDERR]: [LWJGL] [ThreadLocalUtil] "
        "Unsupported JNI version detected, this may result in a crash. Please inform LWJGL developers.\n"
        "[23:53:31] [Render thread/ERROR]: Error while loading the narrator\n"
        "com.mojang.text2speech.Narrator$InitializeException: Unsupported platform FreeBSD\n"
        "\tat com.mojang.text2speech.Narrator.getNarrator(Narrator.java:44)\n"
        // Iris \"Open Shader Pack Folder\" logs a handled ERROR + stack when
        // xdg-open cannot run on Orbis; a clean exit must not open a crash page.
        "[19:29:11] [ForkJoinPool.commonPool-worker-2/ERROR]: Couldn't open url "
        "'file:/data/tessel/games/Fabric_1.20.1/shaderpacks/'\n"
        "java.security.PrivilegedActionException: null\n"
        "\tat java.security.AccessController.wrapException(AccessController.java:394) ~[?:?]\n"
        "\tat net.minecraft.class_156$class_158.method_669(class_156.java:313) ~[?:?]\n"
        "Caused by: java.io.IOException: Cannot run program \"xdg-open\": "
        "Process creation is not supported on Orbis\n"
        "\tat java.lang.ProcessBuilder.start(ProcessBuilder.java:1112) ~[?:?]\n"
        "\tat java.lang.Runtime.exec(Runtime.java:605) ~[?:?]\n"
        "\t... 9 more\n"
        "[23:57:12] [Render thread/INFO]: Stopping!\n");
    assert(!crash_has_latest_crash_signature(game));
    assert(crash_report_load(game, "1.20.1", "1.20.1", NULL,
                             "crash-2026-12-20_16.24.08-client.txt", NULL, 0, &v));
    assert(v.has_crash_evidence == 0);
    assert(!view_contains(v, "Couldn't open url"));
    assert(!view_contains(v, "xdg-open"));
    assert(!view_contains(v, "Process creation is not supported"));
    assert(!view_contains(v, "incompatible JNA"));
    assert(!view_contains(v, "Failed to verify authentication"));
    assert(!view_contains(v, "Failed to fetch user properties"));
    assert(!view_contains(v, "Failed retrieving storage space"));
    assert(!view_contains(v, "Couldn't connect to realms"));
    assert(!view_contains(v, "Mount point not found"));
    assert(!view_contains(v, "narrator"));
    assert(!view_contains(v, "NoClassDefFoundError"));

    // A real uncaught crash after the same noise is still detected and shown.
    snprintf(p, sizeof(p), "%s/latest.log", logdir);
    write_file(p,
        "[21:49:24] [Render thread/INFO]: [STDERR]: [LWJGL] [ERROR] "
        "Incompatible Java and native library versions detected.\n"
        "[21:49:32] [Realms Notification Availability checker #1/INFO]: "
        "Could not authorize you against Realms server: "
        "java.lang.RuntimeException: Failed to parse into SignedJWT: 0\n"
        "[21:50:00] [Render thread/ERROR]: Something broke\n"
        "java.lang.IllegalStateException: real crash boom\n"
        "    at net.minecraft.client.Main.tick(Main.java:42)\n");
    assert(crash_has_latest_crash_signature(game));
    assert(crash_report_load(game, "1.16.5", "1.16.5", NULL,
                             "crash-2026-12-20_16.24.08-client.txt", NULL, 0,
                             &v));
    assert(v.has_crash_evidence == 1);
    assert(view_contains(v, "IllegalStateException: real crash boom"));
    assert(!view_contains(v, "Incompatible Java"));
    assert(!view_contains(v, "Could not authorize you"));
}

static void test_online_skins_key_pair_noise(const char *root) {
    char game[512], logdir[600], p[800];
    snprintf(game, sizeof(game), "%s/online_skins_game", root);
    snprintf(logdir, sizeof(logdir), "%s/logs", game);
    mkdir_p(logdir);
    snprintf(p, sizeof(p), "%s/latest.log", logdir);

    // Real 1.21.11 lines from an offline Online-skins launch (clean exit).
    write_file(p,
        "[11:57:05] [Render thread/INFO]: Connecting to 192.168.0.117, 25565\n"
        "[11:57:05] [Download-1/ERROR]: Failed to retrieve profile key pair\n"
        "com.mojang.authlib.exceptions.MinecraftClientHttpException: Status: 401\n"
        "\tat knot//com.mojang.authlib.minecraft.client.MinecraftClient.readInputStream(MinecraftClient.java:103)\n"
        "\tat knot//com.mojang.authlib.minecraft.client.MinecraftClient.post(MinecraftClient.java:64)\n"
        "\tat knot//com.mojang.authlib.yggdrasil.YggdrasilUserApiService.getKeyPair(YggdrasilUserApiService.java:61)\n"
        "\tat knot//net.minecraft.class_7434.method_43605(class_7434.java:128)\n"
        "\tat knot//net.minecraft.class_7434.method_44291(class_7434.java:77)\n"
        "\tat java.base@25.0.4/java.util.concurrent.CompletableFuture$AsyncSupply.run(CompletableFuture.java:1789)\n"
        "\tat java.base@25.0.4/java.util.concurrent.ThreadPoolExecutor.runWorker(ThreadPoolExecutor.java:1090)\n"
        "\tat java.base@25.0.4/java.util.concurrent.ThreadPoolExecutor$Worker.run(ThreadPoolExecutor.java:614)\n"
        "\tat java.base@25.0.4/java.lang.Thread.run(Thread.java:1474)\n"
        "[11:58:07] [Render thread/INFO]: Stopping!\n");

    // Without the offline+Online-skins launch context it still triggers.
    assert(crash_has_latest_crash_signature(game));
    CrashReportView v;
    assert(crash_report_load(game, "Fabric 1.21.11", "1.21.11", NULL, NULL,
                             NULL, 0, &v));
    assert(v.has_crash_evidence == 1);
    assert(view_contains(v, "Failed to retrieve profile key pair"));

    // Only the handled 401 block is ignored when the launch context allows it.
    assert(!crash_has_latest_crash_signature(game, true));
    assert(crash_report_load(game, "Fabric 1.21.11", "1.21.11", NULL, NULL,
                             NULL, 0, &v, NULL, true));
    assert(v.has_crash_evidence == 0);
    assert(!view_contains(v, "Failed to retrieve profile key pair"));
    assert(!view_contains(v, "MinecraftClientHttpException"));
    assert(!view_contains(v, "getKeyPair"));

    // 26.4.1 uses the same header and authlib 13's exception wording.
    write_file(p,
        "[12:06:25] [Render thread/INFO]: Connecting to 192.168.0.117, 25565\n"
        "[12:06:25] [Download-2/ERROR]: Failed to retrieve profile key pair\n"
        "com.mojang.authlib.exceptions.MinecraftClientHttpException[type=HTTP_ERROR, status=401, response=null]\n"
        "\tat knot//com.mojang.authlib.minecraft.client.MinecraftClient.readServiceResponse(MinecraftClient.java:167)\n"
        "\tat knot//com.mojang.authlib.minecraft.client.MinecraftClient.post(MinecraftClient.java:64)\n"
        "\tat knot//com.mojang.authlib.services.MinecraftServicesUserApiService.getKeyPair(MinecraftServicesUserApiService.java:55)\n"
        "\tat knot//net.minecraft.client.multiplayer.AccountProfileKeyPairManager.fetchProfileKeyPair(AccountProfileKeyPairManager.java:128)\n"
        "\tat java.base@25.0.4/java.util.concurrent.CompletableFuture$AsyncSupply.run(CompletableFuture.java:1789)\n"
        "[12:08:09] [Render thread/INFO]: Stopping!\n");
    assert(crash_has_latest_crash_signature(game));
    assert(!crash_has_latest_crash_signature(game, true));
    assert(crash_report_load(game, "Fabric 26.4.1", "26.4.1", NULL, NULL,
                             NULL, 0, &v, NULL, true));
    assert(v.has_crash_evidence == 0);
    assert(!view_contains(v, "Failed to retrieve profile key pair"));

    // A real crash in the same log must still show with the ignore enabled.
    write_file(p,
        "[11:57:05] [Render thread/INFO]: Connecting to 192.168.0.117, 25565\n"
        "[11:57:05] [Download-1/ERROR]: Failed to retrieve profile key pair\n"
        "com.mojang.authlib.exceptions.MinecraftClientHttpException: Status: 401\n"
        "\tat knot//com.mojang.authlib.minecraft.client.MinecraftClient.readInputStream(MinecraftClient.java:103)\n"
        "\tat knot//com.mojang.authlib.minecraft.client.MinecraftClient.post(MinecraftClient.java:64)\n"
        "\tat knot//com.mojang.authlib.yggdrasil.YggdrasilUserApiService.getKeyPair(YggdrasilUserApiService.java:61)\n"
        "\tat java.base@25.0.4/java.lang.Thread.run(Thread.java:1474)\n"
        "[11:58:04] [Render thread/ERROR]: Ticking entity\n"
        "java.lang.IllegalStateException: real crash boom\n"
        "\tat net.minecraft.client.Main.tick(Main.java:42)\n"
        "[11:58:07] [Render thread/INFO]: Stopping!\n");
    assert(crash_has_latest_crash_signature(game, true));
    assert(crash_report_load(game, "Fabric 1.21.11", "1.21.11", NULL, NULL,
                             NULL, 0, &v, NULL, true));
    assert(v.has_crash_evidence == 1);
    assert(view_contains(v, "IllegalStateException: real crash boom"));
    assert(view_contains(v, "net.minecraft.client.Main.tick"));
    assert(!view_contains(v, "Failed to retrieve profile key pair"));

    // A different status under the same header is not the handled 401 block.
    write_file(p,
        "[11:57:05] [Download-1/ERROR]: Failed to retrieve profile key pair\n"
        "com.mojang.authlib.exceptions.MinecraftClientHttpException: Status: 500\n"
        "\tat knot//com.mojang.authlib.yggdrasil.YggdrasilUserApiService.getKeyPair(YggdrasilUserApiService.java:61)\n"
        "[11:58:07] [Render thread/INFO]: Stopping!\n");
    assert(crash_has_latest_crash_signature(game, true));
    assert(crash_report_load(game, "Fabric 1.21.11", "1.21.11", NULL, NULL,
                             NULL, 0, &v, NULL, true));
    assert(v.has_crash_evidence == 1);
    assert(view_contains(v, "Status: 500"));
}

static void test_marker(const char *root) {
    char marker_dir[512], path[600];
    snprintf(marker_dir, sizeof(marker_dir), "%s/marker", root);
    mkdir_p(marker_dir);
    snprintf(path, sizeof(path), "%s/last_launch.cfg", marker_dir);
    remove(path);
    CrashLaunchMarker m;
    memset(&m, 0, sizeof(m));
    m.state = CRASH_LAUNCH_STARTED;
    snprintf(m.profile, sizeof(m.profile), "Default");
    snprintf(m.version, sizeof(m.version), "26.4.1");
    snprintf(m.game_dir, sizeof(m.game_dir), "/data/tessel/game");
    snprintf(m.prev_crash, sizeof(m.prev_crash),
             "crash-2024-01-01_10.00.00-client.txt");
    assert(crash_marker_write(path, &m));
    struct stat st;
    assert(stat(path, &st) == 0 && (st.st_mode & 0777) == 0644);
    CrashLaunchMarker r;
    memset(&r, 0x7f, sizeof(r));
    assert(crash_marker_read(path, &r));
    assert(r.state == CRASH_LAUNCH_STARTED);
    assert(strcmp(r.profile, "Default") == 0);
    assert(strcmp(r.version, "26.4.1") == 0);
    assert(strcmp(r.game_dir, "/data/tessel/game") == 0);
    assert(strcmp(r.prev_crash, "crash-2024-01-01_10.00.00-client.txt") == 0);
    assert(r.error[0] == '\0');
    assert(r.offline == 0);
    assert(r.online_skins == 0);

    // Failed marker sanitizes newlines and redacts token patterns; launch
    // context flags survive the marker round trip.
    m.state = CRASH_LAUNCH_FAILED;
    m.offline = 1;
    m.online_skins = 1;
    snprintf(m.error, sizeof(m.error),
             "JNI_CreateJavaVM failed\naccessToken=should_not_leak");
    snprintf(m.game_dir, sizeof(m.game_dir), "/data/tessel/games/My_Profile");
    assert(crash_marker_write(path, &m));
    assert(crash_marker_read(path, &r));
    assert(r.state == CRASH_LAUNCH_FAILED);
    assert(r.offline == 1);
    assert(r.online_skins == 1);
    assert(strcmp(r.game_dir, "/data/tessel/games/My_Profile") == 0);
    assert(!contains(r.error, "should_not_leak"));
    assert(contains(r.error, "<redacted>"));
    assert(strchr(r.error, '\n') == NULL);

    // Invalid marker dir is rejected on write and read.
    m.game_dir[0] = '\0';
    snprintf(m.game_dir, sizeof(m.game_dir), "/data/tessel/games/../escape");
    assert(!crash_marker_write(path, &m));
    m.state = CRASH_LAUNCH_STARTED;
    snprintf(m.game_dir, sizeof(m.game_dir), "/data/tessel/game");
    assert(crash_marker_write(path, &m));

    // Old markers without launch-context fields default to normal handling.
    write_file(path, "state=started\ngame_dir=/data/tessel/game\n");
    assert(crash_marker_read(path, &r));
    assert(r.offline == 0);
    assert(r.online_skins == 0);

    // Corrupt / oversized / unknown-state markers fail read safely.
    write_file(path, "state=bogus\ngame_dir=/data/tessel/game\n");
    assert(!crash_marker_read(path, &r));
    write_file(path, "state=started\ngame_dir=relative\n");
    assert(!crash_marker_read(path, &r));
    char big[5000];
    memset(big, 'a', sizeof(big) - 1);
    big[sizeof(big) - 1] = '\0';
    write_file(path, big);
    assert(!crash_marker_read(path, &r));
    assert(!crash_marker_read("/tmp/tessel_crash_no_such_marker", &r));
    assert(crash_marker_clear(path));
    assert(crash_marker_clear(path));  // missing -> true
    assert(crash_marker_read(path, &r) == false);

    // consume reads then removes.
    assert(crash_marker_write(path, &m));
    memset(&r, 0, sizeof(r));
    assert(crash_marker_consume(path, &r));
    assert(r.state == CRASH_LAUNCH_STARTED);
    assert(access(path, F_OK) != 0);
    assert(!crash_marker_consume(path, &r));

    // Atomic temp files are not left behind.
    assert(crash_marker_write(path, &m));
    int entries = 0;
    DIR *d = opendir(marker_dir);
    assert(d != NULL);
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0)
            entries++;
    }
    closedir(d);
    assert(entries == 1);
    assert(crash_marker_clear(path));
}

static int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static std::string url_decode(const char *url) {
    std::string out;
    assert(url != NULL);
    for (size_t i = 0; url[i]; i++) {
        unsigned char c = (unsigned char)url[i];
        if (c == '%') {
            assert(url[i + 1] && url[i + 2]);
            int hi = hex_digit(url[i + 1]);
            int lo = hex_digit(url[i + 2]);
            assert(hi >= 0 && lo >= 0);
            out.push_back((char)((hi << 4) | lo));
            i += 2;
        } else {
            assert(c > 0x20 && c < 0x7f);
            assert(c != ' ' && c != '\n' && c != '\r' && c != '\t');
            out.push_back((char)c);
        }
    }
    return out;
}

static void test_issue_url(void) {
    const char base[] = CRASH_ISSUE_URL;
    CrashReportView v;
    memset(&v, 0, sizeof(v));
    v.launch_failed = 1;
    snprintf(v.profile, sizeof(v.profile), "SecretPlayer");
    snprintf(v.version, sizeof(v.version), "26.4.1");
    snprintf(v.game_dir, sizeof(v.game_dir), "/data/tessel/games/SecretPlayer");
    snprintf(v.launch_error, sizeof(v.launch_error),
             "JNI_CreateJavaVM failed accessToken=secret123 user@example.com 192.168.1.44 /data/tessel/games/SecretPlayer/saves/My World/level.dat profile-id-xyz");
    snprintf(v.crash_summary, sizeof(v.crash_summary),
             "Description: Rendering overlay");
    v.line_count = 8;
    const char *raw_lines[] = {
        "Launch failed",
        "java.lang.NullPointerException: boom",
        "at net.minecraft.client.gui.Gui.render(Gui.java:123)",
        "accessToken=secret123 user@example.com 192.168.1.44 /data/tessel/games/SecretPlayer/saves/My World/level.dat",
        "Caused by: java.io.IOException: disk full",
        "controls\x1b[31m\tand\nnewlines",
        "client_id=12345678-abcd-ef00-1234-567890abcdef refresh_token=secretrefresh mc_access_token=secretmc",
        "/data/tessel/settings.cfg /data/tessel/account.json username=SecretPlayer",
    };
    for (int i = 0; i < v.line_count; i++)
        snprintf(v.lines[i].text, sizeof(v.lines[i].text), "%s", raw_lines[i]);
    v.lines[0].kind = CRASH_LINE_HEADER;
    v.lines[1].kind = CRASH_LINE_ERROR;
    v.lines[2].kind = CRASH_LINE_BODY;
    v.lines[3].kind = CRASH_LINE_BODY;
    v.lines[4].kind = CRASH_LINE_ERROR;
    v.lines[5].kind = CRASH_LINE_BODY;
    v.lines[6].kind = CRASH_LINE_BODY;
    v.lines[7].kind = CRASH_LINE_BODY;

    char url[CRASH_ISSUE_URL_MAX + 1];
    assert(crash_build_issue_url(&v, "1.13", url, sizeof(url)));
    size_t n = strlen(url);
    assert(n > strlen(base) + 16 && n <= CRASH_ISSUE_URL_MAX);
    assert(strncmp(url, base, strlen(base)) == 0);
    assert(strncmp(url + strlen(base), "?title=", 7) == 0);
    assert(strstr(url, "&body=") != NULL);
    assert(strchr(url, ' ') == NULL && strchr(url, '\n') == NULL &&
           strchr(url, '\r') == NULL && strchr(url, '\t') == NULL);
    assert(strstr(url, "secret123") == NULL);
    assert(strstr(url, "user@example.com") == NULL);
    assert(strstr(url, "192.168.1.44") == NULL);
    assert(strstr(url, "SecretPlayer") == NULL);
    assert(strstr(url, "profile-id-xyz") == NULL);
    assert(strstr(url, "/data/tessel") == NULL);
    assert(strstr(url, "12345678-abcd-ef00-1234-567890abcdef") == NULL);
    assert(strstr(url, "client_id=12345678") == NULL);
    assert(strstr(url, "secretrefresh") == NULL);
    assert(strstr(url, "secretmc") == NULL);
    assert(strstr(url, "settings.cfg") == NULL);
    assert(strstr(url, "account.json") == NULL);
    for (size_t i = 0; i < n; i++) {
        if (url[i] == '%')
            assert(i + 2 < n && hex_digit(url[i + 1]) >= 0 &&
                   hex_digit(url[i + 2]) >= 0);
        else
            assert((unsigned char)url[i] > 0x20 &&
                   (unsigned char)url[i] < 0x7f);
    }

    std::string decoded = url_decode(url);
    assert(decoded.rfind(std::string(base) + "?title=", 0) == 0);
    size_t body_pos = decoded.find("&body=");
    assert(body_pos != std::string::npos);
    std::string title = decoded.substr(strlen(base) + 7,
                                       body_pos - (strlen(base) + 7));
    std::string body = decoded.substr(body_pos + 6);
    assert(title.find("Crash in Minecraft 26.4.1:") == 0);
    assert(title.find("accessToken=<redacted>") != std::string::npos);
    assert(title.find("secret123") == std::string::npos);
    assert(title.find("user@example.com") == std::string::npos);
    assert(title.find("192.168.1.44") == std::string::npos);
    assert(title.find("/data/tessel") == std::string::npos);
    assert(title.size() <= CRASH_ISSUE_TITLE_MAX);
    assert(body.find("Tessel 1.13 on PS4") != std::string::npos);
    assert(body.find("Minecraft 26.4.1") != std::string::npos);
    assert(body.find("Redacted crash/log summary:") != std::string::npos);
    assert(body.find("```") != std::string::npos);
    assert(body.find("NullPointerException: boom") != std::string::npos);
    assert(body.find("<redacted>") != std::string::npos);
    assert(body.find("<path>") != std::string::npos);
    assert(body.find("secret123") == std::string::npos);
    assert(body.find("user@example.com") == std::string::npos);
    assert(body.find("192.168.1.44") == std::string::npos);
    assert(body.find("/data/tessel") == std::string::npos);
    assert(body.find("My World") == std::string::npos);
    assert(body.find("12345678-abcd-ef00-1234-567890abcdef") == std::string::npos);
    assert(body.find("secretrefresh") == std::string::npos);
    assert(body.find("secretmc") == std::string::npos);
    assert(body.find("settings.cfg") == std::string::npos);
    assert(body.find("account.json") == std::string::npos);
    assert(body.find("client_id=<redacted>") != std::string::npos);
    assert(body.find("refresh_token=<redacted>") != std::string::npos);
    assert(body.find("mc_access_token=<redacted>") != std::string::npos);
    assert(body.find("username=<redacted>") != std::string::npos);
    assert(body.find('\x1b') == std::string::npos);
    assert(body.back() == '`');

    // Null/generic view still yields a version-prefilled issue URL.
    assert(crash_build_issue_url(NULL, "1.13", url, sizeof(url)));
    decoded = url_decode(url);
    assert(decoded.rfind(std::string(base) +
                             "?title=Tessel 1.13 bug report&body=Tessel 1.13 on PS4",
                         0) == 0);
    assert(decoded.find("What happened:") != std::string::npos);
    assert(decoded.find("Steps to reproduce:") != std::string::npos);

    // View without lines/services still has a useful title and body.
    CrashReportView empty;
    memset(&empty, 0, sizeof(empty));
    snprintf(empty.version, sizeof(empty.version), "1.20.1");
    assert(crash_build_issue_url(&empty, "1.13", url, sizeof(url)));
    decoded = url_decode(url);
    assert(decoded.find("?title=Crash in Minecraft 1.20.1&body=") !=
           std::string::npos);
    assert(decoded.find("What happened:") != std::string::npos);
    assert(decoded.find("Redacted crash/log summary:") == std::string::npos);

    // Long/multi-line input remains bounded, validly encoded and prefixed.
    CrashReportView many;
    memset(&many, 0, sizeof(many));
    snprintf(many.version, sizeof(many.version), "26.4.1");
    snprintf(many.launch_error, sizeof(many.launch_error), "boom");
    many.line_count = CRASH_MAX_LINES;
    for (int i = 0; i < CRASH_MAX_LINES; i++) {
        many.lines[i].kind = (i % 2) ? CRASH_LINE_ERROR : CRASH_LINE_BODY;
        snprintf(many.lines[i].text, sizeof(many.lines[i].text),
                 "line %d: <tag> & stuff ?x=1 caf\xc3\xa9 padding padding padding padding",
                 i);
    }
    assert(crash_build_issue_url(&many, "1.13", url, sizeof(url)));
    n = strlen(url);
    assert(n > strlen(base) && n <= CRASH_ISSUE_URL_MAX);
    assert(strncmp(url, base, strlen(base)) == 0);
    for (size_t i = 0; i < n; i++) {
        if (url[i] == '%')
            assert(i + 2 < n && hex_digit(url[i + 1]) >= 0 &&
                   hex_digit(url[i + 2]) >= 0);
        else
            assert((unsigned char)url[i] > 0x20 &&
                   (unsigned char)url[i] < 0x7f);
    }
    decoded = url_decode(url);
    assert(decoded.find("line 0: <tag> & stuff ?x=1") != std::string::npos);
    assert(decoded.find("caf\xc3\xa9") != std::string::npos);

    // Small buffers are respected; unusable buffers fail with empty output.
    char small[160];
    small[0] = 'x';
    assert(crash_build_issue_url(NULL, "1.13", small, sizeof(small)));
    assert(strlen(small) < sizeof(small));
    assert(strncmp(small, base, strlen(base)) == 0);
    char tiny[8];
    tiny[0] = 'x';
    assert(!crash_build_issue_url(NULL, "1.13", tiny, sizeof(tiny)));
    assert(tiny[0] == '\0');
    assert(!crash_build_issue_url(NULL, "1.13", NULL, 0));
    assert(!crash_build_issue_url(&v, "1.13", tiny, 0));
}

static void test_overrides(void) {
    char root[] = "/tmp/tessel_crash_overrides_XXXXXX";
    assert(mkdtemp(root) != NULL);
    CrashReportView v;
    const char *lits[] = {"SecretPlayer"};
    const char *ov =
        "runtime_env.cfg=[MESA_DEBUG]; jvm_extra.txt=[-Dkeep] token=topsecret";
    assert(crash_report_load(root, "SecretPlayer", "26.4.1", NULL, NULL, lits,
                             1, &v, ov));
    assert(v.overrides_active == 1);
    assert(v.line_count > 0);
    assert(v.lines[0].kind == CRASH_LINE_BODY);
    assert(strncmp(v.lines[0].text, "Advanced overrides active:", 26) == 0);
    std::string joined;
    for (int i = 0; i < v.line_count; i++) {
        if (i) joined += " ";
        joined += v.lines[i].text;
    }
    assert(joined.find("MESA_DEBUG") != std::string::npos);
    assert(joined.find("-Dkeep") != std::string::npos);
    assert(joined.find("token=<redacted>") != std::string::npos);
    assert(joined.find("topsecret") == std::string::npos);

    char url[CRASH_ISSUE_URL_MAX + 1];
    assert(crash_build_issue_url(&v, "1.21", url, sizeof(url),
                                 "runtime_env.cfg=[MESA_DEBUG]"));
    std::string decoded = url_decode(url);
    size_t pos = decoded.find("Advanced overrides active:");
    assert(pos != std::string::npos);
    assert(decoded.find("Advanced overrides active:", pos + 1) ==
           std::string::npos);
    assert(decoded.find("MESA_DEBUG") != std::string::npos);
    assert(decoded.find("topsecret") == std::string::npos);

    assert(crash_build_issue_url(NULL, "1.21", url, sizeof(url),
                                 "runtime_env.cfg=[MESA_DEBUG]; profile JVM=[-Dfoo]"));
    decoded = url_decode(url);
    assert(decoded.find(
               "Advanced overrides active: runtime_env.cfg=[MESA_DEBUG]; profile JVM=[-Dfoo]") !=
           std::string::npos);
    assert(rmdir(root) == 0);
}

static void test_vulkan_hint(void) {
    char root[] = "/tmp/tessel_crash_vkhint_XXXXXX";
    assert(mkdtemp(root) != NULL);
    char p[512];
    snprintf(p, sizeof(p), "%s/logs/latest.log", root);
    write_file(p, "[12:00:00] [Render thread/ERROR]: vkAllocateMemory failed: "
                  "VK_ERROR_OUT_OF_DEVICE_MEMORY\n");
    CrashReportView v;
    assert(crash_report_load(root, "p", "26.4.1", NULL, NULL, NULL, 0, &v));
    assert(v.vulkan_oom_hint == 1);
    assert(v.opengl_fallback_hint == 0);
    unlink(p);

    snprintf(p, sizeof(p), "%s/crash-reports/crash-2026.txt", root);
    write_file(p, "---- Minecraft Crash Report ----\n"
                  "java.lang.RuntimeException: Failed to allocate descriptor pool\n");
    assert(crash_report_load(root, "p", "26.4.1", NULL, NULL, NULL, 0, &v));
    assert(v.vulkan_oom_hint == 1);
    unlink(p);

    // 26.3 OpenGL crash-reset loop hints.
    snprintf(p, sizeof(p), "%s/logs/latest.log", root);
    write_file(p, "[03:02:23] [Render thread/WARN]: Detected unexpected shutdown "
                  "during last game startup: resetting preferred graphics API to Default\n");
    assert(crash_report_load(root, "p", "26.3", NULL, NULL, NULL, 0, &v));
    assert(v.opengl_fallback_hint == 1);
    assert(v.vulkan_oom_hint == 0);
    unlink(p);
    snprintf(p, sizeof(p), "%s/crash-reports/crash-2026.txt", root);
    write_file(p, "---- Minecraft Crash Report ----\n"
                  "java.lang.IllegalStateException: SPVC_ERROR_OUT_OF_MEMORY\n");
    assert(crash_report_load(root, "p", "26.3", NULL, NULL, NULL, 0, &v));
    assert(v.opengl_fallback_hint == 1);
    unlink(p);

    snprintf(p, sizeof(p), "%s/logs/latest.log", root);
    write_file(p, "[12:00:00] [Render thread/INFO]: normal log\n");
    assert(crash_report_load(root, "p", "26.4.1", NULL, NULL, NULL, 0, &v));
    assert(v.vulkan_oom_hint == 0);
    assert(v.opengl_fallback_hint == 0);
    unlink(p);
    snprintf(p, sizeof(p), "%s/logs", root);
    rmdir(p);
    snprintf(p, sizeof(p), "%s/crash-reports", root);
    rmdir(p);
    rmdir(root);
}

static void test_scroll_clamp(void) {
    assert(crash_scroll_clamp(0, 10, 0) == 0);
    assert(crash_scroll_clamp(5, 10, 3) == 0);
    assert(crash_scroll_clamp(30, 10, -4) == 0);
    assert(crash_scroll_clamp(30, 10, 5) == 5);
    assert(crash_scroll_clamp(30, 10, 20) == 20);
    assert(crash_scroll_clamp(30, 10, 99) == 20);
    assert(crash_scroll_clamp(30, 0, 99) == 29);
}

int main(void) {
    char root[] = "/tmp/tessel_crash_report_test_XXXXXX";
    assert(mkdtemp(root) != NULL);
    test_paths();
    test_redaction();
    test_newest_report(root);
    test_load_latest_and_crash(root);
    test_latest_tail_and_truncation(root);
    test_benign_log_noise(root);
    test_online_skins_key_pair_noise(root);
    test_marker(root);
    test_issue_url();
    test_overrides();
    test_vulkan_hint();
    test_scroll_clamp();
    char cmd[600];
    snprintf(cmd, sizeof(cmd), "rm -rf %s", root);
    assert(system(cmd) == 0);
    std::printf("crash_report self-check OK\n");
    return 0;
}
