#include "whats_new.h"
#include "fs_util.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

namespace {

struct RawNote {
    unsigned char kind;
    const char *text;
};

// Brief, pre-wrapped release notes for the current release. Lines are ASCII
// and fit the right-panel body width. Version comes from TESSEL_VERSION at
// runtime via the {VERSION} placeholder (never hard-coded here).
static const RawNote kNotes[] = {
    {WHATS_NEW_HEADING, "What's new in Tessel {VERSION}"},
    {WHATS_NEW_BODY, "Button remapping, LAN discovery fix and fresh offline identity; PS4 confirmation pending."},
    {WHATS_NEW_BLANK, ""},
    {WHATS_NEW_HEADING, "Controller button remapping"},
    {WHATS_NEW_BULLET, "Settings > Controls > Button remapping: separate Menus and In-game profiles."},
    {WHATS_NEW_BULLET, "Defaults unchanged; protected Click/Back/Keyboard/Right click and Pause/Attack/Use stay reachable."},
    {WHATS_NEW_BULLET, "Protected actions cannot share buttons; duplicate non-essential buttons warn and resolve first listed wins."},
    {WHATS_NEW_BULLET, "Reset to default restores both profiles; saved to controls.cfg and included in settings backup."},
    {WHATS_NEW_BULLET, "Native controller raw pad path and launcher controller navigation are unchanged."},
    {WHATS_NEW_BLANK, ""},
    {WHATS_NEW_HEADING, "Native controller (mods)"},
    {WHATS_NEW_BULLET, "Profiles > profile > Native controller (mods): Off by default; 1.21.11 only."},
    {WHATS_NEW_BULLET, "When On, GLFW exposes the raw PS4 pad and Tessel stops turning it into mouse/keyboard."},
    {WHATS_NEW_BULLET, "Requires a controller mod such as Legacy4J on Fabric; without one, the pad will not work in game."},
    {WHATS_NEW_BULLET, "Touchpad still opens the PS4 keyboard. The setting is per-profile and never carries over."},
    {WHATS_NEW_BULLET, "Off keeps controls, launch arguments and behavior unchanged."},
    {WHATS_NEW_BLANK, ""},
    {WHATS_NEW_HEADING, "LAN discovery and offline identity"},
    {WHATS_NEW_BULLET, "LAN discovery fixed with an OpenJDK-derived GPLv2+CE java.base MulticastSocket patch; no new launch flags."},
    {WHATS_NEW_BULLET, "Fresh offline profiles get unique Player_<random> name and UUID; existing profiles, UUIDs and worlds kept."},
    {WHATS_NEW_BULLET, "Rename still works and keeps the stored UUID."},
    {WHATS_NEW_BULLET, "STOP: online-mode servers still reject offline identities; no account/session/signature patch or mod added."},
    {WHATS_NEW_BLANK, ""},
    {WHATS_NEW_HEADING, "Crash report cleanup"},
    {WHATS_NEW_BULLET, "Handled FreeBSD narrator library startup error is ignored, not shown as crash evidence."},
    {WHATS_NEW_BULLET, "Decorative background arcs now use anti-aliased edges."},
    {WHATS_NEW_BLANK, ""},
    {WHATS_NEW_HEADING, "Notes"},
    {WHATS_NEW_BULLET, "Rebuilt libSDL3.so and jre-runtime.bundle; libglfw340.so unchanged since the fullscreen fix."},
    {WHATS_NEW_BULLET, "Old/new hashes are in HANDOFF.md and native/README.md."},
    {WHATS_NEW_BULLET, "Not merged, pushed or released; PS4 confirmation pending."},
    {WHATS_NEW_BULLET, "Includes v1.28 Online skins (needs internet) for 1.21.11 and 26.4.1, clean exit."},
    {WHATS_NEW_BULLET, "Confirmed versions unchanged; Microsoft sign-in is still unavailable."},
};

static bool parse_version(const char *s, unsigned long *major,
                          unsigned long *minor) {
    if (!s || !s[0]) return false;
    size_t n = strlen(s);
    if (n >= WHATS_NEW_VERSION_MAX) return false;
    size_t i = 0;
    if (s[i] < '0' || s[i] > '9') return false;
    unsigned long ma = 0;
    while (s[i] >= '0' && s[i] <= '9') {
        unsigned digit = (unsigned)(s[i] - '0');
        if (ma > (999999ul - digit) / 10ul) return false;
        ma = ma * 10ul + digit;
        i++;
    }
    if (s[i] != '.') return false;
    i++;
    // Release version format uses exactly two minor digits (e.g. 1.09, 1.12).
    if (s[i] < '0' || s[i] > '9' || s[i + 1] < '0' || s[i + 1] > '9')
        return false;
    unsigned long mi = (unsigned long)(s[i] - '0') * 10ul +
                       (unsigned long)(s[i + 1] - '0');
    i += 2;
    if (s[i] != '\0') return false;
    if (major) *major = ma;
    if (minor) *minor = mi;
    return true;
}

static bool is_regular_no_follow(const char *path) {
    if (!path || !path[0]) return false;
    unsigned short mode = 0;
    if (!tessel_lstat_mode(path, &mode)) return false;
    return S_ISREG((mode_t)mode) != 0;
}

static void copy_bounded(char *dst, size_t dst_sz, const char *src) {
    if (!dst || dst_sz == 0) return;
    if (!src) src = "";
    size_t n = strlen(src);
    if (n >= dst_sz) n = dst_sz - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

static std::string substitute_version(const char *src, const char *version) {
    std::string out;
    if (!src) return out;
    const char *tag = "{VERSION}";
    const size_t tag_len = strlen(tag);
    const char *ver = (version && version[0]) ? version : "";
    while (*src) {
        const char *hit = strstr(src, tag);
        if (!hit) {
            out.append(src);
            break;
        }
        out.append(src, (size_t)(hit - src));
        out.append(ver);
        src = hit + tag_len;
    }
    return out;
}

static char *trim_ws(char *s) {
    if (!s) return s;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' ||
                     s[n - 1] == '\r' || s[n - 1] == '\n'))
        s[--n] = '\0';
    return s;
}

} // namespace

bool whats_new_valid_version(const char *version) {
    return parse_version(version, NULL, NULL);
}

int whats_new_compare_versions(const char *a, const char *b) {
    unsigned long amj = 0, ami = 0, bmj = 0, bmi = 0;
    bool av = parse_version(a, &amj, &ami);
    bool bv = parse_version(b, &bmj, &bmi);
    if (!av || !bv) {
        if (av == bv) return 0;
        return av ? 1 : -1;
    }
    if (amj != bmj) return amj < bmj ? -1 : 1;
    if (ami != bmi) return ami < bmi ? -1 : 1;
    return 0;
}

void whats_new_build_view(const char *version, WhatsNewView *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!version) version = "";
    copy_bounded(out->version, sizeof(out->version), version);
    const size_t raw_count = sizeof(kNotes) / sizeof(kNotes[0]);
    for (size_t i = 0; i < raw_count && out->line_count < WHATS_NEW_MAX_LINES;
         i++) {
        WhatsNewLine &ln = out->lines[out->line_count];
        std::string text = substitute_version(kNotes[i].text, version);
        copy_bounded(ln.text, sizeof(ln.text), text.c_str());
        ln.kind = kNotes[i].kind;
        out->line_count++;
    }
    if (out->line_count == 0) {
        static const char *fallback[] = {
            "Tessel {VERSION} is installed.",
            "See README.md for release details.",
        };
        for (size_t i = 0; i < sizeof(fallback) / sizeof(fallback[0]) &&
                           out->line_count < WHATS_NEW_MAX_LINES;
             i++) {
            WhatsNewLine &ln = out->lines[out->line_count];
            std::string text = substitute_version(fallback[i], version);
            copy_bounded(ln.text, sizeof(ln.text), text.c_str());
            ln.kind = WHATS_NEW_BODY;
            out->line_count++;
        }
    }
}

int whats_new_scroll_clamp(int total_lines, int visible_lines, int offset) {
    if (total_lines < 0) total_lines = 0;
    if (visible_lines <= 0) return 0;
    if (total_lines <= visible_lines) return 0;
    const int max_offset = total_lines - visible_lines;
    if (offset < 0) return 0;
    if (offset > max_offset) return max_offset;
    return offset;
}

bool whats_new_state_load(const char *path, WhatsNewState *out) {
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    if (!path || !path[0]) return false;
    if (!is_regular_no_follow(path)) return false;
    long long sz = 0;
    if (!tessel_file_size(path, &sz) || sz <= 0 ||
        sz > (long long)WHATS_NEW_CFG_MAX_BYTES)
        return false;
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    char data[WHATS_NEW_CFG_MAX_BYTES + 1];
    size_t n = fread(data, 1, sizeof(data) - 1, f);
    fclose(f);
    if (n == 0 || n > WHATS_NEW_CFG_MAX_BYTES) return false;
    data[n] = '\0';
    if (strlen(data) != n) return false; // NUL byte in config

    bool found = false;
    char best[WHATS_NEW_VERSION_MAX] = "";
    char *cursor = data;
    while (*cursor) {
        char *nl = strpbrk(cursor, "\r\n");
        if (nl) *nl = '\0';
        char *eq = strchr(cursor, '=');
        if (eq) {
            *eq = '\0';
            char *key = trim_ws(cursor);
            char *val = trim_ws(eq + 1);
            if (strcmp(key, "last_seen_version") == 0 &&
                whats_new_valid_version(val)) {
                copy_bounded(best, sizeof(best), val);
                found = true; // last valid line wins
            }
        }
        if (!nl) break;
        cursor = nl + 1;
        while (*cursor == '\r' || *cursor == '\n') cursor++;
    }
    if (!found) return false;
    out->seen_known = true;
    copy_bounded(out->last_seen_version, sizeof(out->last_seen_version), best);
    return true;
}

bool whats_new_state_save(const char *path, const char *version) {
    if (!path || !path[0] || !whats_new_valid_version(version)) return false;
    char tmp[560];
    int tfd = tessel_open_atomic_temp(path, tmp, sizeof(tmp), 0644);
    if (tfd < 0) return false;
    FILE *f = fdopen(tfd, "wb");
    if (!f) {
        close(tfd);
        unlink(tmp);
        return false;
    }
    bool ok = fprintf(f, "last_seen_version=%s\n", version) > 0;
    if (ok && fflush(f) != 0) ok = false;
    if (ok && fsync(fileno(f)) != 0) ok = false;
    if (fclose(f) != 0) ok = false;
    if (!ok || rename(tmp, path) != 0) {
        unlink(tmp);
        return false;
    }
    return true;
}

bool whats_new_prior_install(const char *data_root) {
    if (!data_root || !data_root[0]) return false;
    char root[480];
    size_t rn = strlen(data_root);
    while (rn > 1 && data_root[rn - 1] == '/') rn--;
    if (rn == 0 || rn >= sizeof(root)) return false;
    memcpy(root, data_root, rn);
    root[rn] = '\0';

    // Existing launcher state files written by prior package launches (and by
    // this feature once seeded). Only file existence/type is checked here;
    // secret configs such as settings.cfg/account.json are never inspected.
    static const char *const markers[] = {
        "launch_profiles.cfg",
        "controls.cfg",
        "diagnostics.cfg",
        ".tessel_runtime_version",
        "natives/.tessel_natives_version",
        "whats_new.cfg",
    };
    for (size_t i = 0; i < sizeof(markers) / sizeof(markers[0]); i++) {
        char path[600];
        int w = snprintf(path, sizeof(path), "%s/%s", root, markers[i]);
        if (w <= 0 || (size_t)w >= sizeof(path)) continue;
        if (is_regular_no_follow(path)) return true;
    }
    return false;
}

WhatsNewDecision whats_new_decision(const WhatsNewState *state,
                                    const char *current_version,
                                    bool prior_install) {
    if (!whats_new_valid_version(current_version)) return WHATS_NEW_NONE;
    if (state && state->seen_known &&
        whats_new_valid_version(state->last_seen_version)) {
        int cmp = whats_new_compare_versions(current_version,
                                             state->last_seen_version);
        if (cmp > 0) return WHATS_NEW_SHOW;
        if (cmp == 0) return WHATS_NEW_NONE;
        return WHATS_NEW_SEED; // downgrade: record current silently
    }
    return prior_install ? WHATS_NEW_SHOW : WHATS_NEW_SEED;
}
