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
    {WHATS_NEW_BODY, "More shader versions, 26.4.1 OpenGL option, RAM offer and prior test changes."},
    {WHATS_NEW_BLANK, ""},

    {WHATS_NEW_HEADING, "Sodium + Iris on more versions (Experimental)"},
    {WHATS_NEW_BULLET, "One-tap pins added for 1.16.5, 1.18.2, 1.19.4, 1.20.5, 1.20.6, 1.21-1.21.4 and 1.21.6-1.21.10."},
    {WHATS_NEW_BULLET, "Every new shader version stays Experimental; none is marked hardware-confirmed."},
    {WHATS_NEW_BULLET, "1.21.5 (Sodium beta only) and Vulkan-only 26.2, 26.3 and other 26.4.x stay unsupported."},
    {WHATS_NEW_BLANK, ""},

    {WHATS_NEW_HEADING, "26.4.1 OpenGL backend (Experimental)"},
    {WHATS_NEW_BULLET, "26.4.1 profiles gain Graphics backend: Vulkan (default) or OpenGL (Experimental)."},
    {WHATS_NEW_BULLET, "Installing Sodium + Iris for 26.4.1 confirms switching that profile to OpenGL."},
    {WHATS_NEW_BULLET, "The default 26.4.1 Vulkan launch, native set and confirmed behavior are unchanged."},
    {WHATS_NEW_BULLET, "OpenGL on 26.4.1 is Experimental and awaits PS4 confirmation; expect lower FPS."},
    {WHATS_NEW_BULLET, "Relinked libspirv-cross with Orbis TLS, fixing a 26.4.1 OpenGL startup crash."},
    {WHATS_NEW_BLANK, ""},

    {WHATS_NEW_HEADING, "Shader RAM offer (confirmation only)"},
    {WHATS_NEW_BULLET, "Below 1024 MB, Sodium + Iris confirmation offers Raise RAM to 1024 MB + install."},
    {WHATS_NEW_BULLET, "Choose Raise RAM, Install without changing RAM, or Cancel; RAM never changes silently."},
    {WHATS_NEW_BULLET, "512/768 MB stay too low for shaders; 1280+ MB keeps the OOM warning; 1536 MB cap kept."},
    {WHATS_NEW_BLANK, ""},

    {WHATS_NEW_HEADING, "Controls: L2 = Shift quick-move"},
    {WHATS_NEW_BULLET, "In menus and inventory, hold L2 as Shift and press Cross to quick-move items."},
    {WHATS_NEW_BULLET, "D-pad Left moves the cursor left again; in gameplay Circle holds Shift for sneak."},
    {WHATS_NEW_BLANK, ""},

    {WHATS_NEW_HEADING, "USB mouse and keyboard (optional)"},
    {WHATS_NEW_BULLET, "Settings > Controls: Mouse and keyboard (Off by default) and Mouse sensitivity."},
    {WHATS_NEW_BULLET, "USB input works alongside the pad; unplugging releases held keys/buttons."},
    {WHATS_NEW_BULLET, "With a USB keyboard, text fields type directly; Touchpad still opens the PS4 keyboard."},
    {WHATS_NEW_BULLET, "Pad mapping, IME Cross/Circle/R2 and cursor stay unchanged when Off."},
    {WHATS_NEW_BULLET, "Launcher menus remain pad-driven; new USB input awaits PS4 confirmation."},
    {WHATS_NEW_BLANK, ""},

    {WHATS_NEW_HEADING, "CPU diagnostic"},
    {WHATS_NEW_BULLET, "Diagnostic logging records the JVM processor count and GC/JIT thread counts."},
    {WHATS_NEW_BULLET, "F3 CPU: 1x is a cosmetic OSHI reporting issue; the JVM already sees 6 CPUs."},
    {WHATS_NEW_BLANK, ""},

    {WHATS_NEW_HEADING, "Accounts"},
    {WHATS_NEW_BULLET, "Microsoft sign-in is currently unavailable; Play Offline is the way to play."},
    {WHATS_NEW_BLANK, ""},

    {WHATS_NEW_HEADING, "Shader exit fix"},
    {WHATS_NEW_BULLET, "Handled Iris 'Open Shader Pack Folder' xdg-open errors no longer open a false crash page."},
    {WHATS_NEW_BULLET, "A normal 1.20.1 exit now returns to the launcher cleanly after using shaders."},
    {WHATS_NEW_BLANK, ""},

    {WHATS_NEW_HEADING, "Notes"},
    {WHATS_NEW_BULLET, "Existing confirmed versions and behavior remain unchanged."},
    {WHATS_NEW_BULLET, "OptiFine is not supported; use Sodium and Iris."},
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
