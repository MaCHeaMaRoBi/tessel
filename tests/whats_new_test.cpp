#include "whats_new.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

static void write_file(const char *path, const char *data) {
    FILE *f = fopen(path, "wb");
    assert(f);
    if (data && *data) fwrite(data, 1, strlen(data), f);
    fclose(f);
}

static std::string read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    assert(f);
    std::string out;
    char buf[256];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
    fclose(f);
    return out;
}

static int dir_count(const char *dir) {
    DIR *d = opendir(dir);
    assert(d != NULL);
    int count = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
        count++;
    }
    closedir(d);
    return count;
}

int main(void) {
    // Version validation and numeric comparison.
    assert(whats_new_valid_version("1.11"));
    assert(whats_new_valid_version("1.12"));
    assert(whats_new_valid_version("1.13"));
    assert(whats_new_valid_version("1.14"));
    assert(whats_new_valid_version("2.00"));
    assert(!whats_new_valid_version(NULL));
    assert(!whats_new_valid_version(""));
    assert(!whats_new_valid_version("1.9"));
    assert(!whats_new_valid_version("1.123"));
    assert(!whats_new_valid_version("v1.12"));
    assert(!whats_new_valid_version("1.12\n"));
    char longver[WHATS_NEW_VERSION_MAX + 1];
    memset(longver, '9', sizeof(longver) - 1);
    longver[sizeof(longver) - 1] = '\0';
    assert(!whats_new_valid_version(longver));
    assert(whats_new_compare_versions("1.09", "1.10") < 0);
    assert(whats_new_compare_versions("1.10", "1.11") < 0);
    assert(whats_new_compare_versions("1.11", "1.12") < 0);
    assert(whats_new_compare_versions("1.12", "1.12") == 0);
    assert(whats_new_compare_versions("1.13", "1.12") > 0);
    assert(whats_new_compare_versions("1.14", "1.13") > 0);
    assert(whats_new_compare_versions("2.00", "1.99") > 0);

    // Decision matrix.
    WhatsNewState st;
    memset(&st, 0, sizeof(st));
    assert(whats_new_decision(&st, "1.12", false) == WHATS_NEW_SEED);
    assert(whats_new_decision(&st, "1.12", true) == WHATS_NEW_SHOW);
    assert(whats_new_decision(NULL, "1.12", true) == WHATS_NEW_SHOW);
    assert(whats_new_decision(NULL, "1.12", false) == WHATS_NEW_SEED);
    st.seen_known = true;
    snprintf(st.last_seen_version, sizeof(st.last_seen_version), "1.11");
    assert(whats_new_decision(&st, "1.12", true) == WHATS_NEW_SHOW);
    assert(whats_new_decision(&st, "1.12", false) == WHATS_NEW_SHOW);
    snprintf(st.last_seen_version, sizeof(st.last_seen_version), "1.12");
    assert(whats_new_decision(&st, "1.12", true) == WHATS_NEW_NONE);
    snprintf(st.last_seen_version, sizeof(st.last_seen_version), "1.13");
    assert(whats_new_decision(&st, "1.12", true) == WHATS_NEW_SEED);
    snprintf(st.last_seen_version, sizeof(st.last_seen_version), "bad");
    assert(whats_new_decision(&st, "1.12", true) == WHATS_NEW_SHOW);
    assert(whats_new_decision(&st, "bad", true) == WHATS_NEW_NONE);

    // Bounded, pre-wrapped view with runtime version placeholder (1.20 notes).
    WhatsNewView v;
    memset(&v, 0x5a, sizeof(v));
    whats_new_build_view("1.20", &v);
    assert(strcmp(v.version, "1.20") == 0);
    assert(v.line_count > 0 && v.line_count <= WHATS_NEW_MAX_LINES);
    bool saw_accounts_notice = false;
    bool saw_usb = false;
    bool saw_usb_settings = false;
    bool saw_usb_default = false;
    bool saw_usb_direct = false;
    bool saw_diag = false;
    bool saw_f3 = false;
    bool saw_optifine = false;
    bool saw_more_versions = false;
    bool saw_experimental = false;
    bool saw_1_21_5_refused = false;
    bool saw_opengl_choice = false;
    bool saw_opengl_install_switch = false;
    bool saw_default_unchanged = false;
    bool saw_spvc_tls_fix = false;
    bool saw_ram_offer = false;
    bool saw_ram_never_silent = false;
    bool saw_ram_cap = false;
    bool saw_exit_fix = false;
    bool saw_exit_fix_clean = false;
    bool saw_l2_shift = false;
    bool saw_l2_dpad = false;
    for (int i = 0; i < v.line_count; i++) {
        const WhatsNewLine &ln = v.lines[i];
        assert(strlen(ln.text) < WHATS_NEW_LINE_MAX);
        assert(strstr(ln.text, "{VERSION}") == NULL);
        for (const unsigned char *p = (const unsigned char *)ln.text; *p; p++) {
            assert(*p >= 0x20 && *p <= 0x7e);
        }
        if (ln.kind == WHATS_NEW_BULLET &&
            strstr(ln.text, "Microsoft sign-in is currently unavailable; Play Offline is the way to play."))
            saw_accounts_notice = true;
        if (strstr(ln.text, "USB mouse and keyboard")) saw_usb = true;
        if (strstr(ln.text, "Settings > Controls: Mouse and keyboard")) saw_usb_settings = true;
        if (strstr(ln.text, "Off by default")) saw_usb_default = true;
        if (strstr(ln.text, "Touchpad still opens the PS4 keyboard")) saw_usb_direct = true;
        if (strstr(ln.text, "JVM processor count and GC/JIT thread counts")) saw_diag = true;
        if (strstr(ln.text, "cosmetic OSHI reporting issue")) saw_f3 = true;
        if (strstr(ln.text, "OptiFine")) saw_optifine = true;
        if (strstr(ln.text, "1.21.6-1.21.10")) saw_more_versions = true;
        if (ln.kind == WHATS_NEW_BULLET &&
            strstr(ln.text, "Every new shader version stays Experimental"))
            saw_experimental = true;
        if (strstr(ln.text, "1.21.5 (Sodium beta only)"))
            saw_1_21_5_refused = true;
        if (strstr(ln.text, "Graphics backend: Vulkan (default) or OpenGL (Experimental)"))
            saw_opengl_choice = true;
        if (strstr(ln.text, "confirm") != NULL &&
            strstr(ln.text, "switching that profile to OpenGL") != NULL)
            saw_opengl_install_switch = true;
        if (ln.kind == WHATS_NEW_BULLET &&
            strstr(ln.text, "default 26.4.1 Vulkan launch") != NULL &&
            strstr(ln.text, "unchanged") != NULL)
            saw_default_unchanged = true;
        if (strstr(ln.text, "libspirv-cross with Orbis TLS") != NULL)
            saw_spvc_tls_fix = true;
        if (strstr(ln.text, "Raise RAM to 1024 MB + install"))
            saw_ram_offer = true;
        if (strstr(ln.text, "RAM never changes silently"))
            saw_ram_never_silent = true;
        if (strstr(ln.text, "1536 MB cap kept"))
            saw_ram_cap = true;
        if (strstr(ln.text, "Open Shader Pack Folder") != NULL &&
            strstr(ln.text, "false crash page") != NULL)
            saw_exit_fix = true;
        if (strstr(ln.text, "normal 1.20.1 exit") != NULL &&
            strstr(ln.text, "cleanly") != NULL)
            saw_exit_fix_clean = true;
        if (strstr(ln.text, "L2 as Shift") != NULL &&
            strstr(ln.text, "quick-move") != NULL)
            saw_l2_shift = true;
        if (strstr(ln.text, "D-pad Left moves the cursor") != NULL &&
            strstr(ln.text, "Circle holds Shift for sneak") != NULL)
            saw_l2_dpad = true;
    }
    assert(saw_l2_shift);
    assert(saw_l2_dpad);
    assert(saw_exit_fix);
    assert(saw_exit_fix_clean);
    assert(saw_more_versions);
    assert(saw_experimental);
    assert(saw_1_21_5_refused);
    assert(saw_opengl_choice);
    assert(saw_opengl_install_switch);
    assert(saw_default_unchanged);
    assert(saw_spvc_tls_fix);
    assert(saw_ram_offer);
    assert(saw_ram_never_silent);
    assert(saw_ram_cap);
    assert(saw_accounts_notice);
    assert(saw_usb);
    assert(saw_usb_settings);
    assert(saw_usb_default);
    assert(saw_usb_direct);
    assert(saw_diag);
    assert(saw_f3);
    assert(saw_optifine);
    WhatsNewView v2;
    whats_new_build_view(NULL, &v2);
    assert(v2.line_count > 0);
    assert(v2.version[0] == '\0');
    whats_new_build_view("1.12", NULL); // null output is a safe no-op

    // Scroll clamp.
    assert(whats_new_scroll_clamp(0, 17, 5) == 0);
    assert(whats_new_scroll_clamp(10, 17, 5) == 0);
    assert(whats_new_scroll_clamp(20, 17, -3) == 0);
    assert(whats_new_scroll_clamp(20, 17, 1) == 1);
    assert(whats_new_scroll_clamp(20, 17, 3) == 3);
    assert(whats_new_scroll_clamp(20, 17, 99) == 3);
    assert(whats_new_scroll_clamp(-5, 17, 2) == 0);
    assert(whats_new_scroll_clamp(20, 0, 2) == 0);

    // Config state load/save in a temp directory.
    char root[] = "/tmp/tessel_whats_new_test_XXXXXX";
    assert(mkdtemp(root) != NULL);
    char cfg[512];
    snprintf(cfg, sizeof(cfg), "%s/whats_new.cfg", root);

    // Missing/malformed state is unseen.
    WhatsNewState loaded;
    loaded.seen_known = true;
    assert(!whats_new_state_load(cfg, &loaded));
    assert(!loaded.seen_known && loaded.last_seen_version[0] == '\0');
    assert(!whats_new_state_load(NULL, &loaded));
    assert(!whats_new_state_load(cfg, NULL));

    // Save is atomic 0644 and leaves no temp files.
    assert(!whats_new_state_save(cfg, "bad"));
    assert(!whats_new_state_save(NULL, "1.12"));
    assert(whats_new_state_save(cfg, "1.12"));
    struct stat stt;
    assert(stat(cfg, &stt) == 0 && ((stt.st_mode & 0777) == 0644));
    assert(strcmp(read_file(cfg).c_str(), "last_seen_version=1.12\n") == 0);
    assert(dir_count(root) == 1);
    assert(whats_new_state_load(cfg, &loaded));
    assert(loaded.seen_known);
    assert(strcmp(loaded.last_seen_version, "1.12") == 0);

    // Overwrite is atomic and reloads the new version.
    assert(whats_new_state_save(cfg, "1.13"));
    assert(whats_new_state_load(cfg, &loaded));
    assert(strcmp(loaded.last_seen_version, "1.13") == 0);
    assert(dir_count(root) == 1);

    // Whitespace/CRLF, unknown keys ignored, last valid line wins.
    write_file(cfg,
               "other=ignored\r\n"
               "last_seen_version = 1.10 \r\n"
               "last_seen_version=bad\r\n"
               "last_seen_version = 1.11\r\n");
    assert(whats_new_state_load(cfg, &loaded));
    assert(loaded.seen_known && strcmp(loaded.last_seen_version, "1.11") == 0);
    write_file(cfg, "last_seen_version=bad\n");
    assert(!whats_new_state_load(cfg, &loaded));
    assert(!loaded.seen_known);
    write_file(cfg, "");
    assert(!whats_new_state_load(cfg, &loaded));

    // Oversized file rejected.
    std::string big(WHATS_NEW_CFG_MAX_BYTES + 1, 'x');
    big += "\n";
    write_file(cfg, big.c_str());
    assert(!whats_new_state_load(cfg, &loaded));

    // NUL byte rejected.
    {
        FILE *nf = fopen(cfg, "wb");
        assert(nf);
        const char data[] = "last_seen_version=1.12\0extra\n";
        fwrite(data, 1, sizeof(data) - 1, nf);
        fclose(nf);
    }
    assert(!whats_new_state_load(cfg, &loaded));

    // Non-regular and symlink paths rejected; symlink save does not follow.
    char sub[600];
    snprintf(sub, sizeof(sub), "%s/sub", root);
    assert(mkdir(sub, 0755) == 0);
    assert(!whats_new_state_load(sub, &loaded));
    char target[600], link[600];
    snprintf(target, sizeof(target), "%s/target.cfg", root);
    snprintf(link, sizeof(link), "%s/link.cfg", root);
    write_file(target, "last_seen_version=1.11\n");
    assert(symlink(target, link) == 0);
    assert(!whats_new_state_load(link, &loaded));
    assert(whats_new_state_save(link, "1.12"));
    assert(strcmp(read_file(target).c_str(), "last_seen_version=1.11\n") == 0);
    assert(strcmp(read_file(link).c_str(), "last_seen_version=1.12\n") == 0);

    // Write failure to missing directory leaves nothing behind.
    char missing[700];
    snprintf(missing, sizeof(missing), "%s/no_such_dir/whats_new.cfg", root);
    assert(!whats_new_state_save(missing, "1.12"));

    // Prior-install detection markers (existence only; settings.cfg ignored).
    char fresh[] = "/tmp/tessel_whats_new_fresh_XXXXXX";
    assert(mkdtemp(fresh) != NULL);
    assert(!whats_new_prior_install(fresh));
    assert(!whats_new_prior_install(NULL));
    assert(!whats_new_prior_install(""));
    char p[700];
    snprintf(p, sizeof(p), "%s/launcher.log", fresh);
    write_file(p, "log only\n");
    assert(!whats_new_prior_install(fresh));
    char sfile[700];
    snprintf(sfile, sizeof(sfile), "%s/settings.cfg", fresh);
    write_file(sfile, "client_id=SECRET\n");
    assert(!whats_new_prior_install(fresh));
    snprintf(p, sizeof(p), "%s/controls.cfg", fresh);
    write_file(p, "invert_y=0\n");
    assert(whats_new_prior_install(fresh));
    remove(p);
    assert(!whats_new_prior_install(fresh));
    snprintf(p, sizeof(p), "%s/launch_profiles.cfg", fresh);
    write_file(p, "active=x\n");
    assert(whats_new_prior_install(fresh));
    remove(p);
    snprintf(p, sizeof(p), "%s/diagnostics.cfg", fresh);
    write_file(p, "verbose_logs=0\n");
    assert(whats_new_prior_install(fresh));
    remove(p);
    snprintf(p, sizeof(p), "%s/.tessel_runtime_version", fresh);
    write_file(p, "1.11\n");
    assert(whats_new_prior_install(fresh));
    char ndir[700], nstamp[720];
    snprintf(ndir, sizeof(ndir), "%s/natives", fresh);
    assert(mkdir(ndir, 0755) == 0);
    snprintf(nstamp, sizeof(nstamp), "%s/.tessel_natives_version", ndir);
    write_file(nstamp, "1.11\n");
    assert(whats_new_prior_install(fresh));
    // Symlinked marker is not accepted as regular state.
    remove(nstamp);
    char ext[700];
    snprintf(ext, sizeof(ext), "%s/external_marker", fresh);
    write_file(ext, "1.11\n");
    assert(symlink(ext, nstamp) == 0);
    remove(p);
    assert(!whats_new_prior_install(fresh));
    remove(nstamp);
    snprintf(p, sizeof(p), "%s/whats_new.cfg", fresh);
    write_file(p, "corrupt=yes\n");
    assert(whats_new_prior_install(fresh));
    remove(p);
    rmdir(ndir);
    remove(ext);
    remove(cfg);
    remove(target);
    remove(link);
    rmdir(sub);
    rmdir(root);
    remove(sfile);
    rmdir(fresh);
    std::printf("whats_new self-check OK\n");
    return 0;
}
